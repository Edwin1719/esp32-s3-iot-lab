# Configuración

Todo lo que se puede cambiar sin tocar la lógica: `config.h`, los ajustes del IDE y las
librerías.

---

## 1. `config.h`

### WiFi (obligatorio)

```c
#define WIFI_SSID  "TU_RED"
#define WIFI_PASS  "TU_CLAVE"
```

| Requisito | Detalle |
|---|---|
| Banda | **2.4 GHz** — el ESP32-S3 no ve 5 GHz |
| Comillas | si el SSID o la clave las contienen, escaparlas con `\` |
| Internet | necesario; la red local sola no basta |

### Ubicación (opcional)

```c
#define LATITUD   "4.711"
#define LONGITUD  "-74.072"
#define ZONA      "America%2FBogota"
#define OFFSET_UTC (-5 * 3600)
```

| Ciudad | LATITUD | LONGITUD |
|---|---|---|
| Bogotá | `"4.711"` | `"-74.072"` |
| Medellín | `"6.244"` | `"-75.581"` |
| Cali | `"3.451"` | `"-76.532"` |
| Barranquilla | `"10.968"` | `"-74.781"` |
| Cartagena | `"10.391"` | `"-75.479"` |

`ZONA` debe ir con `%2F` en lugar de `/` porque va dentro de la URL.
`OFFSET_UTC` está en segundos: Colombia es UTC−5 todo el año, sin horario de verano.

### Intervalos de actualización de datos

```c
#define MS_CLIMA      (10UL * 60UL * 1000UL)   // 10 min
#define MS_ECONOMIA   (15UL * 60UL * 1000UL)   // 15 min
#define MS_NOTICIAS   (30UL * 60UL * 1000UL)   // 30 min
```

| Tema | Valor | Por qué |
|---|---|---|
| Clima | 10 min | Open-Meteo actualiza cada 15 min |
| Economía | 15 min | TRM es diaria; cripto se mueve rápido pero 15 min es razonable |
| Noticias | 30 min | un feed RSS no cambia cada minuto |

> No bajar de 5 minutos: son APIs gratuitas y conviene no abusar. CoinGecko limita a
> ~10–30 llamadas por minuto.

### Ritmo de las páginas

```c
#define MS_POR_NOTICIA     (14UL * 1000UL)    // cada titular
#define MS_POR_PAGINA_ECON (11UL * 1000UL)    // cada página de economía
```

### Duración de cada tema antes de rotar

```c
#define MS_EN_CLIMA     (15UL * 1000UL)
#define MS_EN_ECONOMIA  (2UL * MS_POR_PAGINA_ECON)   // 22 s
#define MS_EN_NOTICIAS  (5UL * MS_POR_NOTICIA)       // 70 s
```

Cada tema declara cuánto dura. Noticias necesita 70 s para pasar los cinco titulares;
clima con 15 s va sobrado.

### Reintento tras fallo

```c
// en InfoDash.ino
const uint32_t espera = (t.estado == Estado::Ok) ? t.intervalo : 30000UL;
```

Si un tema falla, espera **30 s** antes de reintentar. Sin esto, un error de parseo
genera una petición cada 40 ms (pasó durante el desarrollo).

### Colores

```c
#define C_FONDO    0x0000   // negro
#define C_TITULO   0x07FF   // cian
#define C_TEXTO    0xFFFF   // blanco
#define C_ETIQUETA 0x8410   // gris
#define C_VALOR    0xFFE0   // amarillo
#define C_OK       0x07E0   // verde
#define C_ALERTA   0xF800   // rojo
```

Formato RGB565: `R` 5 bits, `G` 6 bits, `B` 5 bits.

---

## 2. Ajustes del IDE de Arduino

| Ajuste | Valor | Consecuencia si está mal |
|---|---|---|
| **Board** | `ESP32S3 Dev Module` | no compila |
| **PSRAM** | **`OPI PSRAM`** | `ERROR: sin memoria para el framebuffer` |
| **Flash Size** | `16MB (128Mb)` | particiones incorrectas |
| **Partition Scheme** | `Custom` | usa el `partitions.csv` incluido |
| **USB CDC On Boot** | `Enabled` | no se ve el log serie |
| **Upload Speed** | `921600` | subida lenta o fallida |
| **CPU Frequency** | `240MHz` | menos rendimiento de dibujo |
| **Flash Mode** | `QIO 80MHz` | arranque más lento |

### El ajuste crítico

```cpp
fb = (uint16_t *)ps_malloc(240 * 320 * 2);   // 150 KB
if (!fb) {
  Serial.println(F("[pantalla] ERROR: sin memoria para el framebuffer"));
}
```

Si PSRAM está deshabilitada o mal configurada, `ps_malloc` devuelve `nullptr` y la
pantalla queda negra. Es el fallo más común al mover el proyecto a otra placa.

---

## 3. Librerías

| Librería | Versión probada | Origen |
|---|---|---|
| **Adafruit GFX Library** | 1.13.0 | Gestor de librerías |

**No se necesita nada más.** `WiFi.h`, `HTTPClient.h` y `WiFiClientSecure.h` vienen con el
core del ESP32.

Deliberadamente **no se usa ArduinoJson**: la lectura de las respuestas se hace con
`jsonNumero()` y `jsonCadena()` de `ui.cpp`.

---

## 4. Archivos que no se deben renombrar

| Archivo | Restricción |
|---|---|
| Carpeta | debe llamarse igual que el `.ino` |
| `InfoDash.ino` | nombre fijo |
| `partitions.csv` | debe estar en la carpeta del sketch para `Partition Scheme: Custom` |

Arduino compila **todos** los `.cpp` y `.h` de la carpeta, así que añadir un tema nuevo
no requiere tocar la configuración del IDE.

---

## 5. Verificación rápida

Con el monitor serie a **115200**:

```
========================================
 InfoDash - panel de informacion
========================================
[red] WiFi OK  IP 192.168.80.142  RSSI -62
[red] hora sincronizada: Mon Nov 23 16:23:31 2026
[tema] actualizando CLIMA
[red] 774 bytes  https://api.open-meteo.com/...
```

| Línea | Significa |
|---|---|
| `WiFi OK` | credenciales y red correctas |
| `hora sincronizada` | NTP funcionó |
| `[tema] actualizando` | pide datos una vez y no repite |
| `[red] XXXX bytes` | la API respondió |

Si aparece `[tema] actualizando` en bucle, el parseo está fallando aunque la red vaya bien.
