# Guía completa — 01 Servidor Wi-Fi

Todo lo necesario para probarlo tú mismo y entender qué hace el código, línea por línea.

---

## 1. Qué vamos a conseguir

El ESP32‑S3 crea **su propia red Wi‑Fi** y sirve una página web. El móvil se conecta a esa
red y ve el estado del chip en vivo. No hay router, no hay internet, no hay nube: el
ESP32 es el servidor.

```
   Móvil / PC                          ESP32-S3
 ┌───────────┐   Wi‑Fi (AP)   ┌──────────────────────┐
 │ navegador │ ◄────────────► │ DHCP + HTTP :80      │
 │ 192.168.4.│                │ 192.168.4.1          │
 └───────────┘                └──────────────────────┘
```

---

## 2. Probarlo en Arduino IDE (paso a paso)

### 2.1 Abrir el proyecto

`File → Open…` y selecciona:

```
ESP32-S3/web_server/web_server.ino
```

> El archivo `.ino` **debe** estar dentro de una carpeta con el mismo nombre.
> Es una regla de Arduino, no un capricho.

### 2.2 Elegir la placa

`Tools → Board → esp32 → ESP32S3 Dev Module`

### 2.3 Configurar las opciones (importante)

`Tools` y deja cada opción así:

| Menú | Valor | Por qué |
|---|---|---|
| **ESP32S3 Dev Module** | ✔ | Es el chip de la placa |
| **USB CDC On Boot** | **Enabled** | Para que `Serial` salga por el USB |
| **CPU Frequency** | 240 MHz | Por defecto |
| **Flash Mode** | **DIO 80 MHz** | Configuración estable en esta placa |
| **Flash Size** | **16MB (128Mb)** | La flash real del módulo |
| **Partition Scheme** | Default 4MB with spiffs | Suficiente para estos proyectos |
| **PSRAM** | **Disabled** | ⚠️ La PSRAM de esta unidad no inicializa |
| **Upload Speed** | 921600 | Si falla, baja a 460800 |
| **USB Mode** | Hardware CDC and JTAG | Por defecto |
| **Port** | **COM7** (`USB JTAG/serial debug unit`) | Es el USB nativo |

> **Si te equivocas en `PSRAM`** (la dejas en OPI/QSPI), el sketch arranca pero pierdes
> memoria y, en el firmware de LAFVIN, provoca reinicios. En estos proyectos: **Disabled**.

### 2.4 Compilar

Pulsa el botón **✓ (Verify)**. Debe terminar con algo como:

```
Sketch uses 908672 bytes (69%) of program storage space.
Global variables use 44504 bytes (13%) of dynamic memory.
```

Si hay errores, mira la sección 7 (problemas comunes).

### 2.5 Subir

Pulsa **→ (Upload)**. Verás el progreso de escritura y al final:

```
Hash of data verified.
Hard resetting via RTS pin...
```

### 2.6 Arrancar el sketch

Si tras subir no pasa nada, pulsa **RESET** una vez
(**BOOT no debe estar pulsado**). El chip debe arrancar el sketch.

### 2.7 Ver el monitor serie

`Tools → Serial Monitor` (o `Ctrl+Shift+M`), velocidad **115200**.

Debes ver exactamente:

```
=== 01 - Servidor Wi-Fi ===
Chip: ESP32-S3 rev 2 | Flash: 16 MB | PSRAM: 0
AP:   ESP32-S3-LAB
Pass: lab12345
URL:  http://192.168.4.1
Servidor HTTP iniciado en el puerto 80
===========================
[10s] heap=261168 clientes=0
```

- `PSRAM: 0` es **correcto** en esta unidad (está deshabilitada a propósito).
- `heap` es la RAM libre; debe quedarse estable, no bajar sin parar.
- `clientes` sube a 1 cuando te conectas desde el móvil.

### 2.8 Probar desde el móvil

1. Ajustes → Wi‑Fi → red **`ESP32-S3-LAB`** → contraseña **`lab12345`**.
   (Puede avisar "sin internet": es normal, es una red local.)
2. Abre el navegador en **`http://192.168.4.1`**.
3. Verás el panel con chip, heap, uptime, clientes, IP y MAC.
4. El uptime avanza cada 2 segundos.

### 2.9 Probar la API a mano

En el navegador del móvil:

```
http://192.168.4.1/api/status
```

Respuesta esperada:

```json
{"chip":"ESP32-S3","rev":2,"cores":2,"flash_mb":16,"psram":0,
 "heap":261168,"uptime_s":42,"clients":1,
 "ip":"192.168.4.1","mac":"32:30:F9:19:09:28"}
```

Desde el PC conectado a la misma red del ESP32:

```powershell
curl http://192.168.4.1/api/status
```

Y para reiniciar:

```
http://192.168.4.1/api/reboot
```

### 2.10 Probar sin IDE (script del laboratorio)

```powershell
cd ESP32-S3
.\tools\build_upload.ps1 -Project web_server -Upload -Port COM7
```

---

## 3. Cómo funciona el código, paso a paso

### 3.1 Librerías

```cpp
#include <WiFi.h>        // radio Wi-Fi y modo AP
#include <WebServer.h>   // servidor HTTP
```

`WiFi.h` es del core de ESP32; `WebServer.h` levanta un servidor HTTP síncrono muy simple
(ideal para aprender).

### 3.2 Constantes

```cpp
namespace {
constexpr uint16_t kHttpPort     = 80;
constexpr uint32_t kSerialBaud   = 115200;
constexpr uint32_t kReportMs     = 5000;
constexpr size_t   kJsonCapacity = 320;

constexpr char kApSsid[]     = "ESP32-S3-LAB";
constexpr char kApPassword[] = "lab12345";
}
```

- `constexpr`: se resuelve en compilación, no ocupa RAM.
- El *namespace* anónimo da **enlazado interno**: nada de esto colisiona con otras librerías.
- La contraseña debe tener **8 caracteres o más** (WPA2).
- El prefijo `k` es la convención de Google C++ para constantes.

### 3.3 El objeto servidor

```cpp
WebServer server(80);
```

Un servidor HTTP escucha en un **puerto**; el 80 es el de `http://` sin número.

### 3.4 `setup()` — se ejecuta una vez

> Este proyecto **solo usa la placa**: no toca pantalla, audio, cámara ni botones.
> Por eso es portable a cualquier ESP32‑S3, con o sin shield.

```cpp
Serial.begin(kSerialBaud);
delay(1200);
```

Velocidad del monitor serie. El `delay` da tiempo a que el USB CDC se conecte;
sin él, las primeras líneas se pierden.

```cpp
WiFi.persistent(false);
WiFi.mode(WIFI_AP);
```

- `persistent(false)`: no guarda la configuración en flash (evita desgaste y arranques raros).
- `WIFI_AP`: **Access Point**. El ESP32 se comporta como un router.

```cpp
WiFi.softAP(AP_SSID, AP_PASS);
```

Crea la red y arranca un **servidor DHCP** que reparte IPs a los clientes.
La IP del ESP32 por defecto es **192.168.4.1**.

```cpp
server.on("/", handleRoot);
server.on("/api/status", handleStatus);
server.on("/api/reboot", handleReboot);
server.onNotFound(handleNotFound);
```

**Tabla de rutas**: "cuando llegue una petición a esta URL, ejecuta esta función".
Es el mismo concepto que un `router` en una web.

```cpp
server.begin();
```

Empieza a escuchar conexiones en el puerto 80.

### 3.5 `loop()` — se repite para siempre

```cpp
void loop() {
  server.handleClient();
  ...
}
```

`handleClient()` revisa si hay una petición pendiente y llama al handler correspondiente.
**Hay que llamarlo continuamente**: si tu loop tarda mucho (por ejemplo con `delay(5000)`),
la web se vuelve lenta o no responde.

### 3.6 Los handlers

```cpp
void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", kPage);
}
```

`send_P` sirve el contenido **directo desde flash**: no crea un `String` ni copia la página a
RAM en cada visita. Es la diferencia entre 0 bytes de heap y ~2 KB por petición.

```cpp
void handleStatus() {
  char body[kJsonCapacity];
  buildStatusJson(body, sizeof body);
  sendJson(200, body);
}
```

El JSON se monta en un buffer de **pila** de 320 bytes; al salir del handler se libera solo.

```cpp
void handleReboot() {
  sendJson(200, "{\"reboot\":true}");
  server.client().stop();   // cierra la conexión
  delay(100);
  ESP.restart();
}
```

Responde, cierra la conexión y reinicia. Si reinicias sin cerrar, el navegador se queda
esperando y muestra un error de red.

### 3.7 El JSON

```cpp
snprintf(out, capacity,
  "{\"chip\":\"%s\",\"rev\":%u,...,\"mac\":\"%s\"}",
  ESP.getChipModel(), ..., WiFi.softAPmacAddress().c_str());
```

`snprintf` escribe en un buffer de tamaño conocido y **trunca** si no cabe: no desborda y no
reserva memoria dinámica. Frente a concatenar `String`, evita fragmentar el heap, que es el
enemigo número uno de un equipo que debe correr semanas sin reiniciarse.

Para JSON grande se usa **ArduinoJson**; para diez campos, `snprintf` es más ligero.

Funciones de `ESP` que se usan:

| Función | Devuelve |
|---|---|
| `ESP.getChipModel()` | `"ESP32-S3"` |
| `ESP.getChipRevision()` | revisión del silicio |
| `ESP.getFlashChipSize()` | bytes de flash |
| `ESP.getPsramSize()` | bytes de PSRAM (0 si está deshabilitada) |
| `ESP.getFreeHeap()` | RAM libre |

### 3.8 El HTML y el JavaScript

```cpp
const char kPage[] PROGMEM = R"HTML(<!doctype html>...)HTML";
```

La página completa vive en **flash** como constante. Con `send_P()` se envía tal cual, sin
pasar por RAM: 2 KB que no se gastan en cada visita.

El `R"HTML(...)HTML"` es un *raw string*: permite escribir HTML con comillas y saltos de línea
sin escaparlos, y el contenido queda almacenado en el binario.

El script del navegador:

```js
async function tick(){
  const r = await fetch('/api/status');
  const d = await r.json();
  document.getElementById('heap').textContent = (d.heap/1024).toFixed(0)+' KB';
  ...
}
tick(); setInterval(tick, 2000);
```

- `fetch` pide `/api/status` al ESP32.
- `r.json()` convierte la respuesta en objeto.
- `setInterval` repite cada 2 s → actualización sin recargar la página.

### 3.9 Por qué la IP es 192.168.4.1

Es la **puerta de enlace** que el ESP32 asigna por defecto en modo AP. Los clientes reciben
`192.168.4.2`, `.3`, etc. por DHCP.

---

## 4. Conceptos que te llevas

| Concepto | Qué es | Dónde lo ves |
|---|---|---|
| **AP** | El ESP32 crea su red | `WIFI_AP`, `softAP()` |
| **STA** | El ESP32 se conecta a un router | (próximo proyecto) |
| **DHCP** | Reparte IPs automáticamente | lo hace `softAP()` |
| **Puerto** | "Puerta" de un servicio | 80 = HTTP |
| **Ruta** | URL → función | `server.on(...)` |
| **HTTP** | Petición/respuesta | `server.send(200, ...)` |
| **JSON** | Texto estructurado para datos | `/api/status` |
| **Heap** | RAM libre dinámica | `ESP.getFreeHeap()` |
| **Flash vs RAM** | Programa vs datos en ejecución | `F()` |

---

## 5. Experimentos (en orden de dificultad)

1. **Cambia el nombre y la contraseña** del AP. Recompila y comprueba que el móvil ve el nuevo.
2. **Cambia el color** de fondo del CSS y recarga.
3. **Añade un contador** de visitas:
   - una variable `int visitas = 0;`
   - `visitas++` en `handleStatus()`
   - añádela al JSON y a la página.
4. **Añade `/api/hora`** que devuelva `millis()/1000`.
5. **Añade un endpoint con parámetro**: `/api/eco?msg=hola` que devuelva el mensaje.
   Pista: `server.arg("msg")`.
6. **Mide el heap** antes y después de tus cambios con `ESP.getFreeHeap()`.
7. **Prueba el límite**: abre la web desde dos móviles y mira el contador de clientes.

---

## 6. Preguntas para comprobar que lo entendiste

1. ¿Por qué el móvil dice "sin internet" al conectarse al AP?
2. ¿Qué pasaría si quitas `server.handleClient()` del `loop()`?
3. ¿Por qué la contraseña debe tener 8 caracteres?
4. ¿Qué diferencia hay entre `text/html` y `application/json`?
5. ¿Por qué `PSRAM` debe estar en Disabled en esta placa?
6. ¿Qué hace `ESP.restart()` y por qué se responde antes de llamarlo?

---

## 7. Problemas comunes

| Síntoma | Causa | Solución |
|---|---|---|
| No aparece el puerto COM7 | Cable de solo carga o puerto equivocado | Usa el USB nativo y un cable de datos |
| `Failed to connect` al subir | No está en modo descarga | BOOT → RESET → soltar BOOT |
| El sketch no arranca tras subir | El reset por RTS no funciona en este puerto | Pulsa RESET (sin BOOT) |
| Monitor serie vacío | `USB CDC On Boot` en Disabled | Ponlo en Enabled y resube |
| Se reinicia en bucle | `PSRAM` habilitada | Ponla en Disabled |
| La web no carga | Estás en otra red Wi‑Fi | Conéctate a `ESP32-S3-LAB` |
| "El puerto está ocupado" | Monitor serie o web flasher abiertos | Ciérralos antes de subir |
| Compila pero no hay red | `softAP` devolvió error | Mira el monitor serie |

---

## 8. Qué sigue

Proyecto de pantalla (pendiente): encender la ST7789 (SPI) y mostrar ahí el mismo estado,
sin depender del navegador.

---

## 9. Optimización aplicada (código actual)

El proyecto pasó de una primera versión didáctica a una versión de producción. Estos son los
cambios y **por qué**:

| Antes | Ahora | Motivo |
|---|---|---|
| `String htmlPage()` con `F()` | `const char kPage[] PROGMEM` + `send_P()` | No copia 2 KB a RAM en cada visita |
| JSON concatenando `String` | `snprintf` en buffer de pila | Sin asignaciones dinámicas ni fragmentación |
| `server.send(String)` | `send_P` + `sendJson()` | Menos objetos temporales |
| Rutas sin método | `server.on(..., HTTP_GET, ...)` | Solo acepta GET; más preciso |
| `handleRoot` con retorno temprano si falla el AP | `startAccessPoint()` reintenta en bucle | El equipo se recupera solo |
| Constantes sueltas | `constexpr` en *namespace* anónimo | Enlazado interno y sin colisiones |
| `Serial.printf` | `Serial.printf_P(PSTR(...))` | Las cadenas de log van a flash |

### Métricas medidas en esta unidad (v1.1.0)

| Métrica | Valor |
|---|---|
| Flash del sketch | 907.536 B (~69 % de la partición de 1,25 MB) |
| Heap libre en reposo | ~258 KB |
| Heap con un cliente conectado | ~253 KB |
| Heap tras 20 peticiones | ~249 KB y **estable** (no hay fuga) |
| Latencia `/api/status` | 92–96 ms (la primera, ~2,9 s por DHCP/ARP) |
| Reinicio remoto | ✅ responde y el uptime vuelve a 0 |
| Validación sin periféricos | ✅ pantalla y audio **desconectados**; AP y API funcionan |

### Checklist para los siguientes proyectos

1. **Sin `String` en rutas calientes**: buffers de pila con `snprintf`.
2. **Recursos estáticos en flash**: `PROGMEM` / `F()` / `PSTR()`.
3. **Sin `delay()` en `loop()`**: máquina de estados por `millis()`.
4. **Constantes `constexpr`** y funciones en *namespace* anónimo.
5. **Método HTTP explícito** en cada ruta.
6. **Errores previstos**: reintentar o informar, nunca quedar mudo.
7. **Medir después de cambiar**: heap, tamaño y latencia.
