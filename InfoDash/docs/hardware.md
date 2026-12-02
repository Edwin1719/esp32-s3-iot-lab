# Hardware

## Placa

| Dato | Valor |
|---|---|
| Chip | ESP32-S3 rev v0.2 |
| Módulo | ESP32-S3-WROOM-1 **N16R8** |
| Flash | 16 MB |
| PSRAM | **8 MB octal (OPI)** |
| Núcleos | 2 @ 240 MHz |
| WiFi | 2.4 GHz |

La PSRAM no es opcional en este proyecto: ahí vive el framebuffer.

## Pantalla

| Dato | Valor |
|---|---|
| Controlador | **ST7789** |
| Resolución | 240 × 320 px |
| Color | 16 bits (RGB565) |
| Interfaz | SPI, modo 0 |
| Frecuencia usada | **40 MHz** |
| Tamaño físico | 2.0 pulgadas |

### Cableado

| Pin pantalla | GPIO | Función |
|---|---|---|
| GND | GND | masa |
| VOC / VCC | **3V3** | alimentación 3,3 V |
| DC | 39 | data / command |
| CS | 47 | chip select |
| CLK | 41 | reloj SPI |
| SDA | **40** | datos SPI (**MOSI**) |
| RES | 4 | reset |
| BLK | 42 | retroiluminación |

> ⚠️ **El pin llamado `SDA` de la pantalla es MOSI de SPI**, no I²C. Si el módulo de
> audio está conectado, su `SDA` va a GPIO1 y el de la pantalla a GPIO40. Confundirlos
> deja la pantalla en negro.
>
> ⚠️ **`VOC` es VCC y va a 3V3**, no a 5 V.
>
> ℹ️ El documento de LAFVIN conecta `RES` al pin `RST` de la placa, mientras que el
> `pinout.md` de este repositorio lo pone en GPIO4. Con GPIO4 funciona porque el driver
> hace `SWRESET` por software, pero si la pantalla no arranca al encender, ese es el
> primer sitio a revisar.

## Alimentación

| Consumo | Valor |
|---|---|
| Placa + WiFi asociado | 40–80 mA |
| Retroiluminación al 100 % | 40–80 mA |
| **Total @ 5 V** | **~130–180 mA** |

Fuente: USB de 5 V (500 mA mínimo) o power bank. Con 10.000 mAh dura ~15 h;
con 20.000 mAh, más de un día.

## Botón

| Botón | GPIO | Uso |
|---|---|---|
| **BOOT** | 0 | pasar al siguiente tema |

Configurado como `INPUT_PULLUP`: pulsar lo lleva a LOW. GPIO0 es pin de *strapping*,
pero usarlo como entrada después del arranque es seguro.

## Lo que NO usa este proyecto

| Periférico | Estado |
|---|---|
| Cámara OV2640 | no se usa |
| Módulo de audio (ES8311/ES7210) | no se usa |
| Botones adicionales | no se usan |

El panel funciona con **pantalla + WiFi** y nada más. Esa es su ventaja: no depende del
resto del kit.

## Compatibilidad con otras pantallas

| Controlador | Cambios necesarios |
|---|---|
| **ST7789** 240×320 | ninguno (es la de este proyecto) |
| ST7735 128×160 | cambiar resolución e init en `pantalla.cpp`; rehacer el layout |
| ILI9341 240×320 | otro init; mismo tamaño, layout reutilizable |
| SSD1306 128×64 | monocromo: hay que reescribir el dibujo |

El layout está pensado para 240 × 320. En pantallas más pequeñas el texto de las
noticias no cabrá con la fuente grande.
