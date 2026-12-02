# Arquitectura

Cómo está organizado el programa y por qué.

---

## El bucle principal

```
                    ┌─────────────────┐
                    │  actualizarReloj │  cada vuelta
                    └────────┬────────┘
                             ▼
              ┌──────────────────────────────┐
              │ ¿toca refrescar el tema?      │──sí──► HTTP + parseo
              └──────────────┬───────────────┘
                             ▼
              ┌──────────────────────────────┐
              │ ¿tick() del tema? (carrusel)  │──sí──► cambia página/titular
              └──────────────┬───────────────┘
                             ▼
              ┌──────────────────────────────┐
              │ ¿BOOT pulsado o rotación?     │──sí──► cambia de tema
              └──────────────┬───────────────┘
                             ▼
              ┌──────────────────────────────┐
              │ ¿necesitaRedibujo?            │──sí──► dibuja + flush
              └──────────────────────────────┘
```

Nada bloquea. La única excepción es el `HTTP GET`: mientras descarga, el bucle se detiene
1–2 s. Aceptable para un panel que refresca cada 10–15 minutos.

---

## El framebuffer

```
   RAM interna            PSRAM
   ┌────────────┐        ┌──────────────────────┐
   │ programa   │        │  240 × 320 × 2 B     │
   │ 49 KB      │        │  150 KB              │
   └────────────┘        │  (el framebuffer)    │
                         └──────────┬───────────┘
                                    │ SPI 40 MHz
                                    ▼
                              ┌──────────┐
                              │ ST7789   │
                              └──────────┘
```

### Por qué un framebuffer

Sin él habría que dibujar directamente por SPI. Eso obliga a borrar y repintar cada
elemento por separado, y el usuario ve el **parpadeo** de la transición.

Con framebuffer:

1. Se dibuja todo en memoria (rápido, sin SPI).
2. Se envía completo en una sola operación de 150 KB.

Resultado: cambio de pantalla limpio, sin parpadeo. Y encima se puede usar
`Adafruit_GFX` para el texto, que dibuja pixel a pixel — inviable directamente por SPI.

### Detalle del byte order

El ST7789 espera el byte alto primero. El ESP32 es little-endian. Por eso `drawPixel()`
guarda el color ya intercambiado:

```cpp
fb[y * PANTALLA_ANCHO + x] = __builtin_bswap16(color);
```

Así `flush()` puede enviar el bloque crudo sin convertirlo en cada frame.

### Coste

| Operación | Tiempo |
|---|---|
| `flush()` completo | ~30–40 ms a 40 MHz |
| Redibujar + flush | ~50 ms |

Se redibuja solo cuando algo cambia, no a 60 fps. Para un panel de texto es de sobra.

---

## La interfaz de los temas

```cpp
struct Tema {
  const char *nombre;
  uint32_t intervalo;      // cada cuánto pedir datos
  uint32_t msEnPantalla;   // cuánto dura antes de rotar
  uint32_t ultimoMs;
  Estado   estado;
  bool (*actualizar)();    // pide datos; false si falló
  void (*dibujar)(Panel&);
  bool (*tick)();          // opcional: true si cambió algo
};
```

| Campo | Para qué |
|---|---|
| `intervalo` | clima 10 min, economía 15, noticias 30 |
| `msEnPantalla` | cada tema dura lo suyo: clima 15 s, noticias 70 s |
| `actualizar` | hace las peticiones y guarda en variables estáticas |
| `dibujar` | pinta usando el estado guardado |
| `tick` | animación propia: el carrusel de noticias y las páginas de economía |

Esta separación es lo que permite que **noticias dure 70 s y clima 15 s** sin casos
especiales en el bucle principal.

### Separación datos / dibujo

`actualizar()` no dibuja. `dibujar()` no hace red.

Consecuencia práctica: al cambiar de tema **no se vuelve a pedir datos**. Se dibuja lo que
ya está en memoria. Eso hace la rotación instantánea y no gasta peticiones.

---

## Política de fallos

| Situación | Comportamiento |
|---|---|
| La API falla | `estado = Fallo`, se reintenta a los 30 s |
| Un endpoint secundario falla | el tema sigue con el principal (si cae el aire, el clima se muestra) |
| Sin WiFi | reintenta cada 5 s, muestra `SIN RED` |
| Sin hora | muestra `--:--` |
| Tema sin datos | `sin datos del clima` + `reintentando...` |

### El bug del reintento

La primera versión reintentaba en cada vuelta del bucle si el tema estaba en `Fallo`:
**una petición cada 40 ms**. Con Open-Meteo eso son 1.500 peticiones por minuto.

Se corrigió con una espera fija:

```cpp
const uint32_t espera = (t.estado == Estado::Ok) ? t.intervalo : 30000UL;
if (!falso && (ahora - t.ultimoMs) < espera) return;
```

---

## Lectura de JSON sin librería

### `jsonNumero(cadena, clave, desde)`

Busca la clave, salta separadores (` ` `:` `"` `[` `,`) y lee dígitos, signo y punto.

```cpp
float t = jsonNumero(r, "\"temperature_2m\":", pc);
```

### `jsonCadena(cadena, clave, desde)`

Busca la clave y devuelve lo que hay entre la primera y la segunda comilla.

```cpp
String v = jsonCadena(r, "\"valor\":");   // "3461.92"
```

### Por qué el parámetro `desde`

Porque el mismo nombre de clave puede aparecer varias veces:

| Caso | Claves repetidas |
|---|---|
| Open-Meteo | `current_units` y `current` |
| CoinGecko | `"usd"` en `bitcoin` y en `pax-gold` |
| datos.gov.co | `"valor"` en el registro de hoy y el de ayer |

Sin `desde`, el parser devuelve el primero que encuentra — correcto solo a veces.

---

## Cómo añadir un tema nuevo

### 1. Crear el archivo

`crypto.cpp`:

```cpp
#include "temas.h"
#include "ui.h"
#include "red.h"
#include "config.h"

static float eth = NAN, ethChg = NAN;

static bool actualizar() {
  String r;
  if (!redGet(F("https://api.coingecko.com/api/v3/simple/price"
                 "?ids=ethereum&vs_currencies=usd&include_24hr_change=true"), r))
    return false;

  const int p = buscar(r, "\"ethereum\"");
  eth    = jsonNumero(r, "\"usd\":", p);
  ethChg = jsonNumero(r, "\"usd_24h_change\":", p);
  return !isnan(eth);
}

static void dibujar(Panel &p) {
  cabecera(p, "CRYPTO", gHora);
  filaEtiqueta(p, 60, "ETHEREUM", String(eth, 2), C_VALOR, 3);
}

Tema gCrypto = { "CRYPTO", 5UL*60UL*1000UL, 12UL*1000UL, 0,
                 Estado::SinDatos, actualizar, dibujar, nullptr };
```

### 2. Registrarlo

`temas.h`:

```cpp
extern Tema gCrypto;
```

`InfoDash.ino`:

```cpp
static Tema *const temas[] = { &gClima, &gEconomia, &gNoticias, &gCrypto };
```

**Nada más.** El IDE compila el archivo automáticamente y la rotación lo incluye.

Lo único que hay que cuidar es que los temas quepan en memoria: cada uno añade sus
variables estáticas (unos pocos bytes) y el programa crece ~2 KB.

---

## Flujo de una petición

```
redGet(url, cuerpo)
   │
   ├─ ¿WiFi conectado? ──no──► redConectar() ──falla──► return false
   │
   ├─ WiFiClientSecure.setInsecure()      ← no valida certificado
   ├─ HTTPClient.begin(tls, url)
   ├─ GET()
   │    ├─ 200 ──► cuerpo = getString()  ──► true
   │    └─ otro ──► log "[red] HTTP xxx" ──► false
   └─ http.end()
```

> ⚠️ **`setInsecure()` desactiva la validación del certificado.** Para datos públicos es
> un compromiso aceptable, pero significa que alguien en medio podría alterar la respuesta.
> Si el panel se va a usar para algo serio, hay que cargar el certificado raíz.

---

## Números del proyecto

| Métrica | Valor |
|---|---|
| Líneas de código | ~900 |
| Archivos | 13 |
| Flash | 1.073.159 B (6 %) |
| RAM estática | 49.084 B (14 %) |
| Framebuffer (PSRAM) | 150 KB |
| Peticiones por hora | ~32 |
| Tráfico por hora | ~60 KB |
