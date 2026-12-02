# Camara_WebServer

Servidor web con cámara para **ESP32-S3**, basado en el ejemplo oficial
`CameraWebServer` de Espressif. Permite ver vídeo en vivo (MJPEG) desde el
navegador, tomar fotos y ajustar el sensor.

Proyecto **12/13** de la Fase 4 del [`roadmap.md`](../docs/roadmap.md).

> **Rol en el laboratorio:** referencia del **ejemplo oficial de Espressif**. Este código no se
> mantiene. El proyecto propio equivalente es [`web_camara`](../web_camara/README.md) (ESP‑IDF),
> con MJPEG, foto y estado. Aquí se conserva porque su panel de control (`/control`, `/reg`,
> `/bmp`…) sirve para diagnosticar y calibrar el sensor: resolución, calidad, AWB/AGC y registros.
>
> Diferencias clave: aquí hay **dos servidores** (`:80` panel, `:81` stream) y un solo espectador
> por stream; `web_camara` sirve todo por `:80` con una página propia más simple.

## Archivos

| Archivo | Origen | ¿Se toca? |
|---|---|---|
| `Camara_WebServer.ino` | Adaptado del ejemplo | Solo si añades funciones |
| `board_config.h` | Adaptado | **Sí**: elegir modelo de cámara |
| `secrets.h` | Nuevo | **Sí**: WiFi obligatorio |
| `partitions.csv` | Adaptado a 16 MB | Rara vez |
| `app_httpd.cpp` | **Original de Espressif** | No |
| `camera_index.h` | **Original de Espressif** | No |
| `camera_pins.h` | **Original de Espressif** | No |

`app_httpd.cpp` es la lógica HTTP del ejemplo, sin modificar. Se respeta su
licencia Apache-2.0 original.

## Antes de compilar

### 1. WiFi

Edita `secrets.h`:

```c
#define WIFI_SSID     "TU_RED_2.4GHZ"
#define WIFI_PASSWORD "TU_CLAVE"
```

El ESP32-S3 **solo ve redes de 2.4 GHz**. Si tu router es de 5 GHz, no aparecerá.

### 2. Configuración de placa

*Herramientas → Placa → ESP32S3 Dev Module*, y:

| Opción | Valor |
|---|---|
| USB CDC On Boot | **Enabled** |
| USB Mode | Hardware CDC and JTAG |
| Flash Size | **16MB (128Mb)** |
| Flash Mode | QIO 80MHz |
| CPU Frequency | 240MHz |
| **PSRAM** | **OPI PSRAM** |
| **Partition Scheme** | **Custom** |

Las dos marcadas son las que importan: sin `OPI PSRAM` falla la asignación de
framebuffer; sin `Custom` el esquema de 1,2 MB se queda corto.

### 3. Cámara

El modelo ya está seleccionado en `board_config.h`:

```c
#define CAMERA_MODEL_ESP32S3_EYE
```

Coincide 13 de 13 con el pinout verificado en este kit:

| Señal | GPIO | | Señal | GPIO |
|---|---|---|---|---|
| XCLK | 15 | | D0 | 11 |
| PCLK | 13 | | D1 | 9 |
| VSYNC | 6 | | D2 | 8 |
| HREF | 7 | | D3 | 10 |
| SIOD | 4 | | D4 | 12 |
| SIOC | 5 | | D5 | 18 |
| | | | D6 | 17 |
| | | | D7 | 16 |

> ⚠️ **SIOD = GPIO4**, que también es el **RST de la pantalla TFT** en esta
> placa. No uses cámara y pantalla a la vez sin resolver el conflicto.

### 4. Monitor serie

115200 baudios.

## Qué debe salir

```
==================================================
 Camara_WebServer - ESP32-S3
==================================================
Modelo compilado : ESP32S3_EYE
XCLK=15  PCLK=13  VSYNC=6  HREF=7  SIOD=4  SIOC=5
Datos D0..D7    : 11 9 8 10 12 18 17 16
PSRAM            : detectada (xxxx KB libres)
Sensor detectado: PID=0x26 (OV2640)
Conectando a "TU_RED"....
WiFi conectado
IP              : 192.168.x.x
Listo. Abre en el navegador:
  http://192.168.x.x/          (control + visor)
```

**El PID es el dato clave: debe ser `0x26` (OV2640).** Si sale otro valor, el
sensor no es el que creíamos.

## URLs

| URL | Qué hace |
|---|---|
| `/` | Página de control con visor en vivo |
| **`:81/stream`** | Solo el MJPEG. **Ojo: puerto 81**, no el 80 |
| `/capture` | Una foto JPEG |
| `/status` | Estado del sensor en JSON |
| `/control?var=framesize&val=8` | Cambiar resolución |

El visor va en el **puerto 80** y el stream en el **81**; el ejemplo usa dos
servidores para que el vídeo no bloquee los controles.

> ⚠️ **Un solo espectador a la vez.** Si una pestaña queda colgada con la imagen
> en negro, retiene la conexión del puerto 81 y bloquea a los demás clientes
> (síntoma: el puerto acepta conexión pero no envía ni un byte, mientras el 80
> sigue respondiendo). Arreglo: cerrar las pestañas del stream, esperar unos
> segundos, o pulsar EN en la placa.

## Si falla

| Síntoma | Causa | Solución |
|---|---|---|
| `esp_camera_init() = 0x105` | No encuentra el sensor | Modelo erróneo en `board_config.h` o flex mal asentado |
| `esp_camera_init() = 0x101` | Sin memoria | Activar `OPI PSRAM` |
| `PSRAM: NO DETECTADA` | Menú mal puesto | Herramientas → PSRAM → OPI |
| Compila pero no abre | Esquema de particiones pequeño | `Partition Scheme: Custom` |
| Se queda en "Conectando..." | Red de 5 GHz o clave mal | Revisar `secrets.h` |
| Se reinicia al abrir `:81/stream` | Brownout o heap | Fuente de 5 V/2 A; mirar el log cada 30 s |

## Qué reportar

Para analizarlo juntos, copia del monitor serie:

1. El **mapa de pines** y el **PID del sensor**.
2. El **error exacto** de `esp_camera_init()` si lo hubo (código hex).
3. Las líneas `[Ns] heap=... psram=... rssi=...` — muestran si hay fuga de
   memoria mientras el stream corre.
4. Si la imagen se ve, un comentario de **resolución, fps y calidad**.

Con eso se puede decidir si subir a UXGA, cambiar `jpeg_quality` o pasar el
proyecto a ESP-IDF (`web_camara`) para producción.
