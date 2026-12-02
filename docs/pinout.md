# Pinout — LAFVIN AI Chatbot Shield (revisión de esta unidad)

Mapa de pines **verificado** contra el firmware original y las pruebas de laboratorio.

## Identidad

| Dato | Valor |
|---|---|
| Chip | ESP32-S3 (rev v0.2, 2 núcleos) |
| Flash | 16 MB |
| PSRAM | 8 MB octal — verificada: 0 errores a 40 y 80 MHz (IDF 5.5.3) |
| MAC | `30:30:F9:19:09:28` |
| AP MAC (SoftAP) | `32:30:F9:19:09:28` |

## Puertos USB‑C

| Puerto | Controlador | Aparece como | Uso recomendado |
|---|---|---|---|
| **UART** (derecho en esta unidad) | CH343 | `USB-Enhanced-SERIAL CH343` (COM5) | Consola UART0 del chip |
| **USB** (izquierdo) | Nativo del ESP32-S3 | `USB JTAG/serial debug unit` (COM7) | Carga de sketches, consola USB CDC |

> En modo descarga el chip escucha por los dos. Si el botón BOOT se queda pegado, el chip
> arranca siempre en `DOWNLOAD` y no ejecuta el firmware.

## Pantalla — ST7789 SPI (320×240)

| Señal | GPIO |
|---|---|
| SCLK | 41 |
| MOSI (SDA) | 40 |
| CS | 47 |
| DC | 39 |
| RST | 4 |
| Backlight (BLK) | 42 |

Configuración observada en el firmware original: `swap_xy = true`, `mirror_x = true`,
`mirror_y = false`, `invert_color = true`, `pclk = 40 MHz`.

## Audio — I²S + códec

| Señal | GPIO |
|---|---|
| MCLK | 38 |
| BCLK | 14 |
| WS (LRCK) | 13 |
| DIN (mic) | 12 |
| DOUT (altavoz) | 45 |
| PA_EN (amplificador) | 48 |

| Códec | Dirección I²C |
|---|---|
| ES8311 (DAC) | dirección por defecto (0x18) |
| ES7210 (ADC, 2 mic) | `0x82` (8 bits) → `0x41` (7 bits) |

Bus I²C: **SDA 1, SCL 2**.

> `PA_EN` (GPIO48) se lee como `1` incluso forzándolo a `0`: en esta revisión está
> tirado a alto por hardware, así que el amplificador queda habilitado. Sin datos de audio
> no hay sonido, pero puede oírse un siseo de fondo.

## Botones

| Botón | GPIO |
|---|---|
| BOOT | 0 |
| UP (página arriba) | 20 *(pendiente de verificar)* |
| DOWN (página abajo) | 19 *(pendiente de verificar)* |

## Cámara — OV2640 (DVP)

**Pinout verificado en laboratorio**: cámara detectada,
PID `0x26`, 5 fotogramas capturados. Corresponde al estándar **ESP32‑S3‑EYE**, no al que
figuraba antes en este documento.

| Señal | GPIO |
|---|---|
| XCLK | **15** |
| PCLK | **13** |
| VSYNC | **6** |
| HREF | **7** |
| SIOD (SDA) | **4** |
| SIOC (SCL) | **5** |
| D0 | **11** |
| D1 | **9** |
| D2 | **8** |
| D3 | **10** |
| D4 | **12** |
| D5 | **18** |
| D6 | **17** |
| D7 | **16** |

> El módulo lleva el conector FPC de cámara en su propia placa; no usa la shield.
> `PWDN` y `RESET` van fijados por hardware (no se controlan por GPIO).

> Los pines de la cámara **comparten** I²C (1/2) y GPIO4 con el reset de pantalla.
> No uses cámara y pantalla a la vez sin revisar el conflicto de GPIO4.

## Notas de alimentación

- El kit pide **5 V / 2 A**. Con menos corriente aparecen reinicios.
- Los dos USB‑C pueden alimentar a la vez.
