# web_camara — cámara IP con ESP-IDF

El ESP32‑S3 lee la cámara **OV2640** y la sirve por Wi‑Fi: vídeo **MJPEG** en vivo, foto bajo
demanda y estado del equipo, en una página propia. Proyecto en **ESP‑IDF 5.5.3**, con el driver
`espressif/esp32-camera` como componente gestionado.

> **Rol en el laboratorio:** es el proyecto de cámara **mantenido**. El otro, `Camara_WebServer`,
> es la referencia del ejemplo oficial de Espressif (Arduino) con panel completo de control; se
> conserva para calibrar el sensor y comparar. Comparativa al final, en *Relación con Camara_WebServer*.

## Estado

| Aspecto | Estado |
|---|---|
| Compilación | ✅ ESP‑IDF 5.5.3, target `esp32s3` |
| Sensor | ✅ **OV2640**, PID `0x26`; 5 fotogramas de 320×240 capturados |
| Pinout | ✅ verificado en esta unidad (estándar ESP32‑S3‑EYE) |
| MJPEG VGA | ✅ ~10 fps, ~70 KB/s según luz y Wi‑Fi |
| `/capture` y `/status` | ✅ |
| PSRAM | ✅ octal a 40 MHz, 2 framebuffers |

## Rutas

| Ruta | Respuesta |
|---|---|
| `/` | Página con el vídeo y las tarjetas de estado |
| `/stream` | MJPEG continuo (`multipart/x-mixed-replace;boundary=frame`) |
| `/capture` | Una foto JPEG |
| `/status` | JSON: sensor, IP, modo AP/STA, RSSI, heap, PSRAM y uptime |

```json
{"sensor":"OV2640","ip":"192.168.4.1","ap":true,"rssi":0,"heap":180000,"psram":7800000,"uptime":42}
```

(valores ilustrativos; `rssi` es 0 en modo AP)

## Hardware

| Señal | GPIO | | Señal | GPIO |
|---|---|---|---|---|
| XCLK | 15 | | D0 | 11 |
| PCLK | 13 | | D1 | 9 |
| VSYNC | 6 | | D2 | 8 |
| HREF | 7 | | D3 | 10 |
| SIOD (SCCB SDA) | 4 | | D4 | 12 |
| SIOC (SCCB SCL) | 5 | | D5 | 18 |
| | | | D6 | 17 |
| | | | D7 | 16 |

El sensor responde en SCCB en `0x30`. XCLK a **20 MHz**, `PIXFORMAT_JPEG`, `FRAMESIZE_VGA`,
`jpeg_quality = 12`, `fb_count = 2`, búferes en PSRAM y `CAMERA_GRAB_LATEST`.

> ⚠️ **SIOD = GPIO4**, que en esta placa es también el **RST de la pantalla TFT**. No uses cámara
> y pantalla a la vez sin resolver el conflicto. (El `D6` es GPIO17: no tiene relación.)

## Requisitos

| Elemento | Valor |
|---|---|
| ESP‑IDF | **5.5.3** (`IDF_PATH=C:\Users\EdwinQuintero\Espressif\v5.5.3\esp-idf`) |
| Target | `esp32s3` |
| Componente | `espressif/esp32-camera` (`main/idf_component.yml`) |
| Flash | 16 MB, `dio`, 40 MHz |
| PSRAM | octal 8 MB a 40 MHz (`sdkconfig.defaults`) |
| Puerto | USB nativo, COM7 en este equipo |

`sdkconfig.defaults` fija flash 16 MB, PSRAM octal 40 MHz, CPU 240 MHz y consola por
USB‑Serial‑JTAG. `sdkconfig` se versiona a propósito: es la configuración verificada.

## Configuración

```powershell
copy web_camara\main\app_config.h.example web_camara\main\app_config.h
```

Edita `app_config.h` (está en `.gitignore`):

```c
#define APP_WIFI_SSID      "TU_RED_2_4GHZ"   // vacío → arranca en modo AP
#define APP_WIFI_PASSWORD  "TU_CLAVE"
#define APP_AP_SSID        "ESP32-CAM"
#define APP_AP_PASSWORD    "cam12345"        // mínimo 8 caracteres
#define APP_HTTP_PORT      80
```

- **STA**: intenta conectar 15 s. Si falla, crea su propio AP.
- **AP de respaldo**: `ESP32-CAM` / `cam12345` (valores por defecto), IP `192.168.4.1`.
- Sin credenciales (`APP_WIFI_SSID` vacío) va directo a AP.

## Compilar y flashear

```powershell
. C:\Espressif\tools\Microsoft.v5.5.3.PowerShell_profile.ps1
cd web_camara
idf.py set-target esp32s3
idf.py build
idf.py -p COM7 flash monitor
```

`idf.py flash` escribe también bootloader y tabla de particiones. Monitor a 115200; para salir,
`Ctrl+]`.

Arranque esperado:

```
I (xxx) CAM: sensor: OV2640
I (xxx) WIFI: AP listo: http://192.168.4.1
I (xxx) WEB: servidor HTTP en el puerto 80
```

## Cómo funciona

| Módulo | Responsabilidad |
|---|---|
| `main.c` | Orquesta: NVS → cámara → Wi‑Fi → servidor |
| `camera.c` | Driver `esp32-camera`, pinout, VGA JPEG en PSRAM |
| `wifi.c` | STA con reintentos; si falla o no hay credenciales → AP |
| `web.c` | `esp_http_server` en el puerto 80 y las cuatro rutas |

El vídeo es un bucle por cliente: `esp_camera_fb_get()` → cabecera `--frame` + JPEG → liberar
framebuffer → 50 ms de pausa. El navegador reemplaza cada parte dentro del `<img>`; no hay
WebSocket ni JavaScript.

| Decisión | Motivo |
|---|---|
| MJPEG en vez de WebSocket | Funciona con `<img>` en cualquier navegador |
| `fb_count = 2` | Mientras uno se envía, el otro se llena |
| Búferes en PSRAM | VGA no cabe bien en RAM interna |
| `GRAB_LATEST` | Siempre el fotograma más reciente, sin colas viejas |
| VGA + calidad 12 | Equilibrio detalle/ancho de banda (~70 KB/s) |
| AP de respaldo | Funciona sin configurar nada |
| `Connection: close` en `/capture` | Evita conexiones colgadas |
| Proteger RSSI con `if (!wifi_is_ap())` | Llamar a la API STA en modo AP reiniciaba el equipo |

## Pruebas

```powershell
# 3 s de stream: cuántos bytes llegan
curl.exe -m 3 -o NUL -w "%{size_download}\n" http://192.168.4.1/stream

curl.exe -o foto.jpg http://192.168.4.1/capture
curl.exe http://192.168.4.1/status
```

En PowerShell, `curl` es alias de `Invoke-WebRequest`: usa `curl.exe`.

## Problemas

| Síntoma | Causa |
|---|---|
| `Detected camera not supported` (`0x106`) | Pinout equivocado: el bus SCCB está en GPIO 4/5 |
| `[I2C]`/sensor desconocido | Módulo mal asentado en el flex o sin alimentación |
| No aparece el AP | El móvil fuerza HTTPS o tiene datos móviles activos |
| Se queda en `conectando a ...` | Red de 5 GHz (el S3 solo ve 2.4), SSID o clave |
| Imagen negra con un cliente | Otro cliente retiene el stream; `lru_purge_enable` lo libera |
| Reinicio al abrir `/status` | Regresión histórica ya corregida: no llamar a la API STA en modo AP |

## Límites

- Sin autenticación ni HTTPS: solo laboratorio.
- Sin grabación, sin audio, sin detección de movimiento ni de personas.
- 2–3 espectadores como máximo por ancho de banda.
- Sin OTA ni mDNS.

## Documentación

| Documento | Contenido |
|---|---|
| [`GUIA.md`](GUIA.md) | Historia real, decisiones, demo de 3 minutos, FAQ y glosario |
| [`../docs/pinout.md`](../docs/pinout.md) | Pinout verificado de la placa completa |
| [`../Camara_WebServer/`](../Camara_WebServer/) | Referencia Arduino con panel de control del sensor |

## Relación con Camara_WebServer

| | `web_camara` (este) | `Camara_WebServer` |
|---|---|---|
| Framework | ESP‑IDF 5.5.3 | Arduino core 3.x |
| Origen | Código propio, 4 módulos | Ejemplo oficial de Espressif adaptado |
| Controles del sensor | Fijos en código | Panel completo: resolución, calidad, AWB/AGC, registros |
| Servidores | Uno, puerto 80 | Dos: `:80` panel + `:81` stream |
| Rutas | `/`, `/stream`, `/capture`, `/status` | Además `/control`, `/bmp`, `/xclk`, `/reg`, `/greg`, `/pll` |
| Mantenimiento | Activo | Solo referencia |

Para ajustar brillo, contraste, resolución o ver registros del sensor, usa `Camara_WebServer`.
Para el proyecto integrado y modificable, usa este.
