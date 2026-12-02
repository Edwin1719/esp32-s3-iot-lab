# 🛠️ Diagnostico_ESP

Suite de auditoría y caracterización de hardware para **ESP32-S3** (Dual-Core Xtensa LX7).

Herramienta de diagnóstico por monitor serie: no requiere hardware externo ni recompilar. Se
escribe un número y se ejecuta la prueba.

| Dato | Valor |
|---|---|
| Firmware | `Diagnostico_ESP` v1.0.0 |
| Archivo | `Diagnostic_esp32.ino` (~453 líneas) |
| Core | esp32 **3.x** (probado con 3.3.12) |
| Placa | ESP32-S3 (ESP32S3 Dev Module) |
| Uso de flash | 342.642 B (26 % de 1.310.720 B) |
| RAM estática | 23.632 B (7 %) |

## 📑 Tabla de contenidos

- [Menú interactivo](#-menú-interactivo)
- [Características](#-características)
- [Arquitectura del ESP32-S3](#-arquitectura-del-esp32-s3)
- [Requisitos e instalación](#-requisitos-e-instalación)
- [Desglose técnico de las pruebas](#-desglose-técnico-de-las-pruebas)
- [Reporte Markdown](#-reporte-markdown)
- [Soak test](#8--soak-test-90-s)
- [JSON](#9--json)
- [Resolución de problemas](#-resolución-de-problemas)
- [Limitaciones conocidas](#-limitaciones-conocidas)
- [Licencia](#-licencia)

---

## ⚡ Menú interactivo

Al abrir el monitor serie a **115200 baudios** aparece:

```
DIAGNOSTICO_ESP | ESP32-S3 rev2 | arranque: power-on

1 chip  2 mac  3 i2c  4 spi  5 gpio  6 reporte  7 reset  8 soak  9 json  >
```

| Tecla | Prueba | Qué hace |
|---|---|---|
| `1` | Chip y memoria | Modelo, revisión, núcleos, SRAM, Flash y PSRAM |
| `2` | MAC de fábrica | Lee la MAC del eFuse |
| `3` | Escáner I2C | Barrido 0x01–0x7F con timeout |
| `4` | Verificación SPI | Patrones y detección de loopback |
| `5` | Auditoría GPIO | Descubre el estado real de cada GPIO |
| `6` | Reporte Markdown | Bloque listo para copiar |
| `7` | Reset | Reinicia el chip |
| `8` | **Soak test** | 90 s midiendo temperatura, heap y PSRAM |
| `9` | **JSON** | Informe de una línea para scripts |

- Acepta el número en cualquier parte de la línea (`3`, ` 3 `, `opcion 3`).
- Si no llega entrada en **2 minutos**, vuelve a mostrar el menú. Nunca se queda bloqueado.

---

## ⚡ Características

- **Menú CLI por monitor serie**, sin hardware externo ni recompilación.
- **Auditoría del silicio:** modelo, revisión, núcleos, frecuencia y **motivo del último reset**
  (`power-on`, `brownout`, `panico`, `wdt`…), útil para diagnosticar reinicios espontáneos.
- **Memoria:** SRAM total/libre/%, heap mínimo histórico, Flash, tamaño del sketch y PSRAM.
- **Prueba de PSRAM real:** asigna 2 KB con `ps_malloc`, escribe un patrón y lo relee. Si el
  patrón no coincide, la PSRAM está dañada. No se limita a preguntar el tamaño.
- **MAC de fábrica desde el eFuse**, con indicación de si es universal (OUI) o local.
- **Escáner I2C** con `Wire.setTimeOut(50)`: un bus con SDA pegado a nivel bajo no cuelga la placa.
- **SPI con detección de loopback:** compara byte a byte lo enviado contra lo recibido y distingue
  entre *loopback OK*, *sin loopback* y *coincidencia parcial*.
- **Descubrimiento de GPIO en ejecución:** compara pull-up contra pull-down y clasifica cada pin
  como libre, fijado en alto, fijado en bajo o anómalo. No lleva una lista fija de pines "buenos".
- **Reporte Markdown** para adjuntar a documentación o control de calidad.

---

## 🧠 Arquitectura del ESP32-S3

```text
               +---------------------------------------------------+
               |             ESP32-S3 System On Chip               |
               |                                                   |
               |  +-------------------+   +-------------------+    |
               |  | Xtensa LX7 Core 0 |   | Xtensa LX7 Core 1 |    |
               |  |   Up to 240 MHz   |   |   Up to 240 MHz   |    |
               |  +-------------------+   +-------------------+    |
               |    Vector Ext (AI)         Vector Ext (AI)        |
               |                                                   |
               |  +---------------------------------------------+  |
               |  |       Internal SRAM (512 KB Total)          |  |
               |  +---------------------------------------------+  |
               |                                                   |
               |  +------------------+     +------------------+    |
               |  |  USB-CDC / JTAG  |     |  eFuse Controller|    |
               |  +------------------+     +------------------+    |
               +--------+--------------------------+---------------+
                        |                          |
                +-------+-------+          +-------+-------+
                |  External     |          |  External     |
                |  SPI Flash    |          |  OPI/QSPI     |
                | (4MB - 16MB)  |          |  PSRAM (8MB)  |
                +---------------+          +---------------+
```

Puntos que importan para el diagnóstico:

- **La SRAM es interna y no se puede ampliar**; la PSRAM es externa y su fallo es silencioso si
  solo se consulta el tamaño. De ahí la prueba de escritura/lectura.
- **El bus de Flash/PSRAM ocupa GPIO 26–37.** Leerlos como GPIO puede corromper memoria: el
  programa los excluye.
- **La MAC vive en el eFuse**, no en la flash: sobrevive al borrado y sirve como identificador fijo.

---

## 🔧 Requisitos e instalación

**Hardware:** módulo ESP32-S3 (N16R8 recomendado), cable USB **de datos** y fuente de 5 V / 2 A.
Con menos corriente aparecen reinicios por *brownout* que el diagnóstico reportará como tales.

### 1. Core ESP32

En *Archivo → Preferencias → URL adicionales para el gestor de placas*:

```
https://espressif.github.io/arduino-esp32/package_esp32_index.json
```

Luego en *Herramientas → Placa → Gestor de placas*, instalar **esp32** (3.x).

### 2. Configuración de la placa

| Opción | Valor |
|---|---|
| Placa | `ESP32S3 Dev Module` |
| **USB Mode** | **`CDC on Boot`** ← crítico |
| CPU Frequency | `240 MHz` |
| Flash Size | la de tu módulo (16 MB en N16R8) |
| PSRAM | `OPI PSRAM` en módulos N16R8 |
| Partition Scheme | `Huge APP (3MB No OTA)` **o** `Custom` |

`CDC on Boot` hace que el puerto serie virtual exista desde el arranque. Sin esa opción el monitor
aparece vacío y parece que el programa no corre.

> **Sobre `Custom`:** este proyecto incluye su propio `partitions.csv` (copia de `huge_app.csv`
> del core), así que funciona con `Huge APP` **y** con `Custom`. Eso evita el error más común al
> alternar con `Camara_WebServer`, que también usa `Custom`:
>
> ```
> gen_esp32part.exe: error: can't open '.../partitions.csv'
> ```
>
> Ese error significa que el esquema está en `Custom` y falta el archivo en la carpeta del sketch.
> La tabla incluida es de 4 MB en total (3 MB de app), compatible con placas de 4 MB o más.

### 3. Nombre del archivo

El IDE de Arduino exige que el `.ino` se llame **igual que la carpeta**:

```
Diagnostic_esp32/
└── Diagnostic_esp32.ino
```

Si el archivo se llama distinto, el IDE responde *«main file missing from sketch»* y no abre el
proyecto.

---

## 🔬 Desglose técnico de las pruebas

### 1 · Chip y memoria

```cpp
ESP.getChipModel(), ESP.getChipRevision(), ESP.getChipCores(), ESP.getCpuFreqMHz()
esp_reset_reason()                    // power-on, brownout, panico, wdt...
ESP.getHeapSize(), ESP.getFreeHeap(), ESP.getMinFreeHeap()
ESP.getFlashChipSize(), ESP.getFlashChipSpeed()
ESP.getSketchSize(), ESP.getFreeSketchSpace()
ESP.getPsramSize(), ESP.getFreePsram()
```

Salida típica:

```
[1] ESP32-S3 rev2  2 nucleos  240 MHz  reset=power-on
    SRAM 245/320 KB libres (76%)  minimo 210 B
    Flash 16 MB @ 80 MHz  sketch 334878/1310720 B
    PSRAM 8 MB  7800 KB libres  R/W: OK
```

La prueba de PSRAM escribe el patrón `i * 7 + 13` en 2 KB y lo verifica. Un patrón que no
coincide indica memoria defectuosa, no un problema de configuración.

### 2 · MAC de fábrica

Lee los 48 bits bajos de `ESP.getEfuseMac()`. El bit 1 del primer octeto distingue entre MAC
universal (asignada por el OUI de Espressif) y localmente administrada.

```
[2] MAC eFuse 30:30:F9:19:09:28 (universal)
```

### 3 · Escáner I2C

```cpp
Wire.begin(kSda, kScl);       // SDA=1, SCL=2
Wire.setClock(100000);
Wire.setTimeOut(50);          // imprescindible
```

Recorre `0x01`–`0x7F` y lista las direcciones que responden con ACK.

```
[3] I2C SDA=1 SCL=2
    0x18
    0x41
    2 dispositivo(s)
```

> Reporta **direcciones**, no identifica el chip. Varios dispositivos comparten dirección
> (0x68 es tanto un DS3231 como un MPU6050), así que adivinar el modelo desde la dirección sería
> un dato falso. La identificación real requiere leer registros del dispositivo.

### 4 · Verificación SPI

Se envían 32 bytes con la secuencia `0xA5 ^ (i*3)` y se comparan con lo recibido.

```
[4] SPI SCK=12 MISO=13 MOSI=11 CS=10
    32 B en 84 us, coincidencias 32/32
    loopback OK
```

Interpretación:

| Coincidencias | Significado |
|---|---|
| 32/32 | Loopback correcto: MOSI y MISO puenteados, bus sano |
| 0/32 | Sin loopback; normal si no hay puente ni periférico |
| parcial | Revisa el puente o el dispositivo conectado |

> Esta prueba **escribe** en el bus. Desconecta los periféricos SPI que no quieras perturbar.

### 5 · Descubrimiento de GPIO

Aquí está la diferencia entre **medir** y **asumir**. El código no lleva una lista de «pines
buenos»: recorre `GPIO0..GPIO48` y, para cada pin, compara dos lecturas.

1. con **pull-up interno** → si el pin está libre, debe leerse `HIGH`;
2. con **pull-down interno** → si está libre, debe leerse `LOW`.

| up | dn | Clasificación |
|---|---|---|
| HIGH | LOW | **libre** — el pin sigue a la resistencia interna; nada lo fuerza |
| HIGH | HIGH | **en alto** — pull-up externo o periférico que lo mantiene arriba |
| LOW | LOW | **en bajo** — a GND o periférico que lo mantiene abajo |
| LOW | HIGH | **anómalo** — un driver externo conmuta con la resistencia interna |

```
[5] GPIO: descubrimiento por pull-up / pull-down
    Descubiertos 25 pines auditables: 25 libres, 0 en alto, 0 en bajo
```

Ese es el resultado de una placa **sin nada conectado**: los 25 pines siguen a la resistencia
interna. Si aparece alguna línea `GPIO xx en alto/bajo`, hay un periférico, un pull-up externo o
un corto en ese pin.

El máximo es **25 pines**, no más: el resto del rango se omite por las razones de la tabla de
abajo.

**Solo se lee.** Ningún pin se configura como salida, así que la prueba no puede dañar un
periférico conectado.

**Qué dice el resultado y qué no.** El nivel indica si **algo** está conectado al pin; no indica
**qué** es. Que GPIO39 se lea en bajo significa que hay un dispositivo manteniéndolo abajo, no
que ese pin sea el `DC` de una pantalla. La función de cada pin está en el esquemático de la
placa: ningún firmware puede deducirla leyendo un nivel.

**Pines omitidos** (esto sí es silicio y arranque, no una suposición sobre tu placa):

| Pines | Motivo |
|---|---|
| 0, 3, 45, 46 | *Strapping*: su nivel al arrancar decide el modo de boot |
| 26–37 | Bus de Flash y PSRAM: excitarlos corrompe memoria |
| 19, 20 | USB nativo (D− / D+) |
| 43, 44 | UART0; en este kit va al CH343 del segundo USB |
| 22–25 | No existen en el ESP32-S3 |

Omitirlos no es descartar «pines malos»: es no tocar lo que el arranque está usando.

### 6 · Reporte Markdown

Genera un bloque listo para copiar (ver sección siguiente).

### 7 · Reset

`ESP.restart()` tras 300 ms, para que el monitor alcance a mostrar el mensaje.

### 8 · Soak test (90 s)

Una sola pasada no ve nada de lo que importa para quien va a diseñar un circuito con la placa:
un fallo térmico, una fuga de heap o una PSRAM que solo falla en direcciones altas.

Durante **90 segundos**, cada 2 s:

- lee `temperatureRead()` y guarda mínimo y máximo;
- registra el **heap mínimo** alcanzado;
- escribe un patrón de 4 KB en PSRAM con **semilla distinta en cada muestra**, lo relee y cuenta
  los errores (no valida dos veces la misma dirección con los mismos datos).

```
[8] SOAK TEST 90 s (tecla q para abortar)
    90 s, 45 muestras
    Temperatura: min 38.5 max 43.8 C (limite 85)
    Heap minimo: 249856 B
    PSRAM libre minima: 7944 KB, errores de patron: 0
    Integridad: OK
```

Solo imprime el resumen al terminar: durante la prueba el puerto queda libre para la tecla `q`,
que **aborta y conserva lo medido**.

Interpretación honesta: `Integridad: OK` significa que la PSRAM no falló y que no se superó el
límite de 85 °C. **No** significa que 244 KB de heap sean suficientes: eso depende de tu firmware.

### 9 · JSON

Emite **una sola línea** con todo lo medido. Si antes corriste el soak, incluye sus resultados.

```json
{"diag":{"fw":"1.0.0","chip":{"model":"ESP32-S3","rev":2,"cores":2,"mhz":240,"reset":"power-on"},"mac":"30:30:F9:19:09:28","mem":{"sram_total":327680,"sram_free":249856,"sram_min":212,"flash_mb":16,"sketch":343018,"psram_mb":8,"psram_free":8134000},"psram":{"present":true,"rw":"OK"},"temp":41.2,"i2c":{"sda":1,"scl":2,"count":2,"addr":[24,65]},"spi":{"bytes":32,"matches":32,"micros":84,"loopback":true},"gpio":{"audited":27,"free":25,"high":1,"low":1,"anomalous":0},"soak":{"ran":true,"seconds":90,"samples":45,"psram_errors":0,"heap_min":249856,"temp_min":38.5,"temp_max":43.8}}}
```

Campo por campo:

| Campo | Significado |
|---|---|
| `chip.reset` | Motivo del arranque; `brownout` delata alimentación insuficiente |
| `mem.sram_min` | Heap mínimo histórico desde el arranque |
| `psram.rw` | `OK` o `FALLO` según el patrón escrito y releído |
| `temp` | °C, o `null` si el sensor no responde |
| `i2c.addr` | Direcciones en **decimal** que respondieron con ACK |
| `spi.loopback` | `true` solo si los 32 bytes volvieron idénticos |
| `gpio.*` | Conteos del descubrimiento: libre / alto / bajo / anómalo |
| `soak.*` | Presente solo si se ejecutó el soak |

Comparar dos placas o dos ejecuciones es cuestión de guardar la línea y diferenciarlas:

```bash
python -m json.tool < informe.json
```

> El JSON se compone con `Serial.printf`, no con una librería. Si tu script falla al parsear,
> revisa primero si el monitor serie cortó la línea a mitad.

---

## 📄 Reporte Markdown

El firmware imprime un bloque delimitado por cercas, listo para pegar en un informe:

````markdown
# ESP32-S3 ESP32-S3 rev2

- MAC: 30:30:F9:19:09:28
- CPU: 240 MHz, 2 nucleos
- SRAM: 245/320 KB
- Flash: 16 MB
- PSRAM: 8 MB
- Reset: power-on
- Uptime: 42 s
````

> La línea `SRAM` es **libre/total**. El reporte no incluye fecha real porque la placa no tiene
> RTC ni sincronización NTP; se usa `Uptime` en su lugar. Poner una fecha inventada sería peor
> que no poner ninguna.

---

## 🩺 Resolución de problemas

| Síntoma | Causa probable | Solución |
|---|---|---|
| El monitor no muestra nada | Falta `CDC on Boot` | Activar esa opción y volver a cargar |
| `Failed to connect` / timeout | Cable solo de carga o BOOT pegado | Probar otro cable; mantener BOOT al cargar |
| El menú no responde | Falta `Enter` o baudios incorrectos | Escribir el número y pulsar `Enter`; 115200 |
| Reinicios aleatorios | `brownout` por falta de corriente | Fuente de 5 V / 2 A; el reporte lo dirá |
| PSRAM «no presente» | No habilitada o el módulo no la tiene | `OPI PSRAM` en Herramientas |
| PSRAM `R/W: FALLO` | Memoria defectuosa | El módulo está dañado |
| I2C sin dispositivos | Cableado o falta de pull-ups | Revisar SDA/SCL; 4.7 kΩ típicos |
| SPI `sin loopback` | No hay puente MOSI–MISO | Es lo esperado; puentea para probar |

---

## ⚠️ Limitaciones conocidas

- **I2C:** devuelve direcciones, no modelos de chip.
- **SPI:** sin puente MOSI–MISO solo mide tiempos de transferencia, no integridad.
- **GPIO:** distingue libre / alto / bajo, pero **no identifica la función** de cada pin: eso está
  en el esquemático. Un pin libre en el conector y uno no conectado internamente se ven igual.
- **Fecha:** el reporte usa `Uptime`, no fecha real.
- **PSRAM:** la prueba es de 2 KB (4 KB en el soak); un fallo en zonas altas puede pasar desapercibido.
- **Soak test:** 90 s fijos; no hace un barrido completo de los 8 MB de PSRAM ni mide consumo.
- **JSON:** se compone con `printf`, sin librería; no incluye checksum de la línea.

---

## 📁 Estructura

```
Diagnostic_esp32/
├── Diagnostic_esp32.ino   # firmware (~453 líneas)
├── partitions.csv         # solo para el esquema "Custom" (3 MB app)
└── README.md              # este documento
```

---

## 📜 Licencia

MIT. Se permite uso comercial, modificación, distribución y sublicencia.

EL SOFTWARE SE ENTREGA «TAL CUAL», SIN GARANTÍA DE NINGÚN TIPO, EXPRESA O IMPLÍCITA, INCLUIDAS
LAS GARANTÍAS DE COMERCIABILIDAD, ADECUACIÓN A UN PROPÓSITO PARTICULAR E INFRACCIÓN DE DERECHOS.

Las pruebas SPI e I2C **escriben en los buses**. Ejecútalas solo sobre hardware que puedas
perturbar.
