# Laboratorio ESP32-S3

> **Este README es la guía del laboratorio completo, no de un proyecto.** Aquí están el mapa de
> carpetas, el estado real del hardware, el entorno común y las convenciones. Cada proyecto tiene
> su propia documentación dentro de su carpeta (ver [Catálogo de proyectos](#catálogo-de-proyectos)).

Espacio de trabajo para aprender IoT con la placa de desarrollo **ESP32-S3**. Cada proyecto parte
de la placa y le va agregando los periféricos que necesite (pantalla ST7789, códec ES8311/ES7210,
cámara OV2640, sensores) para construir distintos tipos de aplicaciones.

![Interfaz de Atlas: reactor central, barras de frecuencia y panel de actividad](https://grabcad.com/screenshots/pics/e6f271073ee5dbfe7bbb470140c9050b/large.png)

---

## Qué es este repositorio

Un laboratorio de IoT y voz sobre **ESP32-S3**. Cada carpeta es un proyecto independiente que parte
del mismo hardware y del mismo kit, y le añade un periférico o una capacidad: servidor web con API
JSON, cámara IP, panel con pantalla, asistentes de voz, diagnóstico de hardware y OTA.

| Bloque | Qué encontrarás | Dónde |
|---|---|---|
| **8 proyectos** | Web, cámara IP, panel con pantalla, cuatro asistentes de voz, auditoría de hardware, OTA y control de LED | [Catálogo de proyectos](#catálogo-de-proyectos) |
| **7 sondas de hardware** | Sketches mínimos para verificar o descubrir el cableado antes de culpar al código | [`pruebas_perifericos/`](pruebas_perifericos/) |
| **2 bloques de infraestructura** | Script de compilación y documentación del laboratorio | [Infraestructura compartida](#infraestructura-compartida) |

### Por dónde empezar

| Si quieres… | Empieza por |
|---|---|
| Comprobar que la placa y el kit funcionan | [`Diagnostic_esp32`](Diagnostic_esp32/) |
| Entender el patrón base (medir → decidir → publicar → avisar) | [`web_server`](web_server/) |
| Ver algo en pantalla | [`InfoDash`](InfoDash/) |
| Hablar con el dispositivo | [`ChatBot_ESP`](ChatBot_ESP/) |
| Diagnosticar un periférico que no responde | [`pruebas_perifericos/`](pruebas_perifericos/) |

Cada carpeta tiene su propio `README.md` con el montaje, las pruebas y lo que se aprende.

---

## Estado del hardware

Verificado en laboratorio. Es la **única** tabla de estado del repositorio: si algo cambia, se
cambia aquí.

| Componente | Modelo / dato | Estado | Dónde se verificó |
|---|---|---|---|
| MCU | ESP32-S3, rev **v0.2**, 2 núcleos @240 MHz | ✅ | `Diagnostic_esp32` |
| Flash | 16 MB | ✅ | `Diagnostic_esp32` |
| PSRAM | 8 MB octal | ✅ 0 errores a 40 y 80 MHz con ESP‑IDF 5.5.3; en Arduino con **OPI PSRAM** | `web_camara`, `InfoDash` |
| Pantalla | ST7789 **240 × 320**, 2.0", SPI | ✅ driver propio | `InfoDash`, `pruebas_perifericos/TestPantalla` |
| Audio | ES8311 (DAC) + ES7210 (ADC) + altavoz | ✅ | `ChatBot_ESP`, `pruebas_perifericos/AudioTest` y `MicTest` |
| Cámara | OV2640, DVP, PID `0x26` | ✅ 5 fotogramas de 320×240 | `web_camara`, `Camara_WebServer` |
| Botón BOOT | GPIO0 | ✅ | `InfoDash` |
| Botones UP / DOWN | GPIO20 / GPIO19 | ⏳ **pendiente de verificar** | `docs/pinout.md` |
| Botones táctiles | 4 sueltos, sin integrar | ⏳ | — |
| Shield | LAFVIN AI Chatbot | ✅ | — |
| Alimentación | 5 V / 2 A (power bank 3,1 A) | ✅ | — |

Pinout completo y verificado por periférico: [`docs/pinout.md`](docs/pinout.md).

### Limitaciones y conflictos conocidos

Estas cuatro condiciones explican la mayoría de los fallos raros. Están verificadas:

1. **GPIO4 está compartido.** Es el `RST` de la pantalla y a la vez el `SIOD` (SCCB) de la cámara.
   No se pueden usar pantalla y cámara a la vez sin resolver ese conflicto.
2. **El módulo de audio necesita 5 V**; la pantalla usa **3,3 V**. No confundir los rieles.
3. **`PA_EN` (GPIO48) está tirado a alto por hardware.** Se lee `1` aunque se fuerce a `0`: el
   amplificador siempre está habilitado y puede oírse un siseo de fondo sin audio.
4. **La PSRAM no la inicializa el core de Arduino por defecto.** En ESP‑IDF se usa a 40 MHz; en
   Arduino hay que activar **OPI PSRAM** en las opciones de placa (`InfoDash` lo hace para su
   framebuffer de 150 KB). El script `tools/build_upload.ps1` compila con `PSRAM=disabled` porque
   es el denominador común de los sketches base; los proyectos que la necesitan se compilan con su
   propio FQBN.

---

## Entorno

### ESP‑IDF (cámara y proyectos con PSRAM)

| Dato | Valor |
|---|---|
| Versión | **v5.5.3** (la misma del firmware original del kit) |
| IDF_PATH | `C:\Users\EdwinQuintero\Espressif\v5.5.3\esp-idf` |
| Herramientas | `C:\Espressif\tools` |
| Python del entorno | `C:\Espressif\tools\python\v5.5.3\venv` |
| Activación | acceso directo **IDF_v5.5.3_Powershell** del escritorio |

Activación manual en cualquier terminal:

```powershell
. C:\Espressif\tools\Microsoft.v5.5.3.PowerShell_profile.ps1
idf.py --version
```

Flujo de un proyecto IDF:

```powershell
idf.py set-target esp32s3
idf.py build
idf.py -p COM7 flash monitor
```

> EIM instaló su propio Python: no interfiere con el de Anaconda.

### Arduino IDE (prácticas de placa sola y periféricos)

- **Arduino IDE 2.3.10** + core **esp32 3.3.12** (instalado y en uso).
- `arduino-cli` **1.6.0** incluido en la IDE:
  `%LOCALAPPDATA%\Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe`

### Configuración de placa (FQBN)

La que usa `tools/build_upload.ps1`:

```
esp32:esp32:esp32s3:FlashSize=16M,PSRAM=disabled,FlashMode=dio,CDCOnBoot=cdc,USBMode=hwcdc,PartitionScheme=default
```

| Opción | Valor | Motivo |
|---|---|---|
| `FlashSize` | 16M | Flash real del módulo |
| `PSRAM` | disabled | Denominador común: el core no la inicializa sin activarla |
| `FlashMode` | dio | Configuración estable observada |
| `CDCOnBoot` | cdc | `Serial` sale por el USB nativo |
| `USBMode` | hwcdc | USB-Serial-JTAG del ESP32-S3 |

**Ese FQBN no sirve para todos.** Los proyectos con requisitos propios se compilan con el suyo:

| Proyecto | Requisito de placa |
|---|---|
| `InfoDash` | **OPI PSRAM**, 16 MB, particiones **Custom**, USB CDC |
| `ChatBot_ESP/ESP_Ollama` | `PSRAM=opi` y partición **Huge APP** |
| `ChatBot_ESP/Gemini/APISERIAL_LIVE` | `PSRAM=opi` y partición **Huge APP** |
| `esp32s3-monitor` | Cualquier esquema con **dos** particiones de aplicación (`default` sirve; "No OTA" y "Huge APP" no) |
| `web_camara` | ESP‑IDF: `idf.py`, no Arduino |
| Resto (`web_server`, `esp32s3-web-led`, `Diagnostic_esp32`, `ChatBot_ESP/Gemini/APISERIAL`, sondas) | FQBN del script |

### Compilar y subir

```powershell
# Solo compilar
.\tools\build_upload.ps1 -Project web_server

# Compilar y subir
.\tools\build_upload.ps1 -Project web_server -Upload -Port COM7

# Tras mover o renombrar una carpeta
.\tools\build_upload.ps1 -Project pruebas_perifericos/ScanPairs -Clean -Upload
```

El puerto del **USB nativo** aparece como `USB JTAG/serial debug unit` (COM7 en este equipo).
El del **CH343/UART** aparece como `USB-Enhanced-SERIAL CH343` (COM5).

---

## Infraestructura

### Diagrama del laboratorio

```mermaid
flowchart LR
    subgraph PC["Portátil · Windows 11"]
        IDE["Arduino IDE 2.3.10"]
        CLI["arduino-cli 1.6.0"]
        CORE["Core esp32 3.3.12"]
        IDF["ESP-IDF 5.5.3"]
        MON["Monitor serie / captura"]
    end

    subgraph DEV["ESP32-S3 · rev v0.2 · 16 MB"]
        FW["Firmware (sketch o app IDF)"]
        AP["SoftAP + DHCP"]
        WEB["HTTP :80 + JSON"]
    end

    CLIENT["Cliente: móvil / PC"]

    IDE --> CORE
    CLI --> CORE
    IDF --> FW
    CORE -- "USB CDC · COM7" --> FW
    MON <-. "logs 115200" .-> FW
    FW --- AP
    FW --- WEB
    AP -. "Wi-Fi 2.4 GHz" .-> CLIENT
    WEB -. "http://192.168.4.1" .-> CLIENT
```

Si tu visor no renderiza Mermaid, esta es la misma topología en texto:

```
┌──────────────────────────────┐   USB    ┌──────────────────────────────┐
│ Portátil (Windows 11)        │◄────────►│ ESP32-S3 (rev v0.2)          │
│  Arduino IDE 2.3.10          │  COM7    │  firmware (sketch o app IDF) │
│  arduino-cli 1.6.0           │          │  SoftAP + DHCP + HTTP :80    │
│  ESP-IDF 5.5.3               │          │  192.168.4.1                 │
└──────────────────────────────┘          └───────────────┬──────────────┘
                                                          │ Wi-Fi 2.4 GHz
                                                          ▼
                                          ┌──────────────────────────────┐
                                          │ Cliente: móvil o PC          │
                                          │ http://192.168.4.1           │
                                          └──────────────────────────────┘
```

### Software

| Herramienta | Versión | Rol |
|---|---|---|
| Windows 11 Home Single Language | build 26300 · 64 bits | Sistema del laboratorio |
| Arduino IDE | **2.3.10** | Edición, compilación y subida |
| arduino-cli | **1.6.0** (commit `50a0e80da`) | Automatización desde `tools/` |
| Core esp32 | **3.3.12** | Soporte del ESP32-S3 |
| Core arduino:esp32 | 2.0.18-arduino.5 | Instalado también (no se usa aquí) |
| ESP‑IDF | **5.5.3** | `web_camara` y PSRAM a 40 MHz |
| esptool | **4.5.1** y **5.3.1** | Grabación de la flash |
| PowerShell | 5.1 (Desktop) | Scripts del laboratorio |
| Python | Anaconda 3 (3.13.5) | Captura y análisis del puerto serie. **No está en el PATH**: se usa desde Anaconda Prompt |

### Puertos y red

| Recurso | Valor |
|---|---|
| USB nativo (carga + CDC) | **COM7** — `USB JTAG/serial debug unit` |
| UART (CH343) | **COM5** — `USB-Enhanced-SERIAL CH343` |
| Red del AP de `web_server` | `ESP32-S3-LAB` / `lab12345` (fija en el código) |
| Red del AP de `web_camara` | `ESP32-CAM` por defecto, editable en `app_config.h`; si se rellena `APP_WIFI_SSID`, arranca en **STA** |
| `esp32s3-monitor`, `esp32s3-web-led`, `Camara_WebServer` | Modo **STA**: se conectan a la red de casa (credenciales en `secrets.h`) |
| IP del dispositivo en modo AP | `192.168.4.1` |
| MAC del chip | `30:30:F9:19:09:28` |
| MAC del AP | `32:30:F9:19:09:28` |

### Flujo de trabajo

1. Editar el `.ino` (o el código IDF).
2. Compilar: `.\tools\build_upload.ps1 -Project <carpeta>`.
3. Subir: añadir `-Upload -Port COM7` (y `-Clean` si moviste la carpeta).
4. Pulsar **RESET** si no arranca solo.
5. Monitor serie a **115200**.
6. Probar (navegador / API / pantalla).
7. Medir (heap, latencia) y documentar.

---

## Catálogo de proyectos

La raíz contiene **proyectos** (firmware con su documentación), **sondas de hardware** e
**infraestructura compartida**. No todas las carpetas son un proyecto.

### Proyectos

| Proyecto | Qué hace | Tecnología | Estado | Documentación |
|---|---|---|---|---|
| [`web_server`](web_server/) | AP + servidor HTTP + API JSON + reinicio remoto | Arduino | ✅ | README · GUIA · ENTENDER |
| [`web_camara`](web_camara/) | Cámara IP: MJPEG, foto y estado | **ESP-IDF 5.5.3** | ✅ mantenido | README · GUIA |
| [`Camara_WebServer`](Camara_WebServer/) | Referencia del ejemplo oficial de Espressif: panel completo de control del sensor (`/control`, `/reg`, `/bmp`) | Arduino | 📚 referencia, **no se mantiene** | README |
| [`InfoDash`](InfoDash/) | Panel de escritorio con 3 temas rotativos (clima, economía, noticias) en ST7789 | Arduino + PSRAM | ✅ | README + 5 documentos en `docs/` |
| [`ChatBot_ESP`](ChatBot_ESP/) | Cuatro asistentes: Xiaozhi (nube), ESP_Ollama (voz local con el PC), Gemini Live (voz) y Gemini serial (texto) | Arduino + Python | ✅ 2 · ⚠️ 2 | README general + `Xiaozhi/` y `Gemini/` |
| [`Diagnostic_esp32`](Diagnostic_esp32/) | Auditoría de hardware por monitor serie: menú 1–9 (chip, MAC, I²C, SPI, GPIO, reporte, reset, soak 90 s, JSON) | Arduino | ✅ | README |
| [`esp32s3-monitor`](esp32s3-monitor/) | Panel web en vivo (temperatura, WiFi, memoria, uptime) + **OTA por WiFi** | Arduino | ✅ | README |
| [`esp32s3-web-led`](esp32s3-web-led/) | Control de un LED por navegador, con autenticación Basic | Arduino | ✅ | README |

### Sondas de hardware — `pruebas_perifericos/`

Siete sketches de un solo propósito para **verificar o descubrir cableado**. No son aplicaciones:
se graban, se leen por el monitor serie y se descartan. Son la primera parada cuando un periférico
no responde.

| Sonda | Para qué |
|---|---|
| [`ScanPairs`](pruebas_perifericos/ScanPairs/) | Prueba 24 pares SDA/SCL contra `0x18`, `0x40`, `0x41` para **descubrir los pines** del bus del códec |
| [`AudioTest`](pruebas_perifericos/AudioTest/) | Escanea I²C, inicializa el ES8311 y reproduce un tono de 440 Hz a petición |
| [`MicTest`](pruebas_perifericos/MicTest/) | Inicializa el ES7210 y dibuja un vúmetro con el audio capturado |
| [`TestSonidoPlaca2`](pruebas_perifericos/TestSonidoPlaca2/) | Audio con **pines configurables** y diagnóstico en 4 pasos (sustituye a los dos anteriores en la placa 2) |
| [`TestPantalla`](pruebas_perifericos/TestPantalla/) | Driver mínimo del ST7789 240×320 por SPI, sin librerías externas |
| [`TestMicro`](pruebas_perifericos/TestMicro/) | Solo escaneo I²C: dice si la placa 2 tiene códec de micrófono |
| `panel_botones/botones_shield` | Escanea GPIO como `INPUT_PULLUP` para **descubrir los pines** de los botones UP/DOWN |

> Distinción importante: `Diagnostic_esp32` audita el chip **completo** con un menú;
> `pruebas_perifericos` son sondas **por periférico**, mínimas y sin menú.

### Infraestructura compartida

| Carpeta | Contenido |
|---|---|
| [`tools`](tools/) | `build_upload.ps1` — compila y sube cualquier proyecto con `arduino-cli` y el FQBN del laboratorio |
| [`docs`](docs/) | `pinout.md` (pines verificados), `roadmap.md` (plan y protocolo del chatbot), `img/` (diagramas y figuras), `herramientas_web/` (copias de utilidades web para ESP32) |

> **Contabilidad de carpetas.** La raíz tiene 12 carpetas: 8 de proyecto (`web_server`,
> `web_camara`, `Camara_WebServer`, `InfoDash`, `ChatBot_ESP`, `Diagnostic_esp32`,
> `esp32s3-monitor`, `esp32s3-web-led`), 1 de sondas (`pruebas_perifericos`), 2 de
> infraestructura (`tools`, `docs`) y 1 residuo (`ESP_Ollama`, ver
> [Pendientes conocidos](#pendientes-conocidos)).

### Configuración y secretos

Ningún archivo con credenciales se versiona. Todos tienen su plantilla:

| Archivo real | Proyecto | Plantilla |
|---|---|---|
| `Camara_WebServer/secrets.h` | `Camara_WebServer` | ✅ `secrets.h.example` |
| `esp32s3-monitor/secrets.h` | `esp32s3-monitor` | ✅ `secrets.h.example` |
| `esp32s3-web-led/secrets.h` | `esp32s3-web-led` | ✅ `secrets.h.example` |
| `InfoDash/config.h` | `InfoDash` | ✅ `config.h.example` |
| `web_camara/main/app_config.h` | `web_camara` | ✅ `app_config.h.example` |
| `ChatBot_ESP/ESP_Ollama/secrets.h` | `ChatBot_ESP` | ✅ `secrets.h.example` |
| `ChatBot_ESP/Gemini/APISERIAL/secrets.h` | `ChatBot_ESP` | ✅ `secrets.h.example` |
| `ChatBot_ESP/Gemini/APISERIAL_LIVE/secrets.h` | `ChatBot_ESP` | ✅ `secrets.h.example` |

---

## Estructura

```
ESP32-S3/
├── README.md                      ← este archivo
├── .gitignore                     ← un solo archivo para todos los proyectos
├── LICENSE                        ← MIT; excepción Apache-2.0 en Camara_WebServer
│
├── web_server/                    ← 01 · AP + HTTP + API JSON (Arduino)
│   ├── web_server.ino
│   ├── README.md · GUIA.md · ENTENDER.md
│   └── build/                     (no versionado)
├── web_camara/                    ← cámara IP (ESP-IDF)
│   ├── CMakeLists.txt
│   ├── sdkconfig.defaults
│   ├── README.md · GUIA.md
│   ├── docs/
│   └── main/                      (app_config.h + app_config.h.example)
├── Camara_WebServer/              ← referencia del ejemplo de Espressif (Arduino)
│   ├── Camara_WebServer.ino
│   ├── app_httpd.cpp · camera_index.h · camera_pins.h · board_config.h
│   ├── secrets.h(.example)        (secrets.h no se versiona)
│   ├── partitions.csv
│   └── README.md
├── InfoDash/                      ← panel con 3 temas en ST7789 (Arduino + PSRAM)
│   ├── InfoDash.ino · pantalla.* · red.* · temas.* · ui.* · config.h(.example)
│   ├── partitions.csv
│   ├── README.md
│   └── docs/                      (arquitectura, configuración, hardware, fuentes, mejoras)
├── ChatBot_ESP/                   ← 4 asistentes de voz y texto
│   ├── README.md
│   ├── Xiaozhi/                   (firmware de terceros: solo documentación)
│   ├── ESP_Ollama/                (sketch + servidor Python en el PC)
│   └── Gemini/                    (APISERIAL y APISERIAL_LIVE)
├── Diagnostic_esp32/              ← auditoría de hardware, menú 1–9
│   ├── Diagnostic_esp32.ino
│   ├── partitions.csv
│   └── README.md
├── esp32s3-monitor/               ← panel web + OTA
│   ├── esp32s3-monitor.ino
│   ├── secrets.h(.example)
│   ├── LICENSE
│   └── README.md
├── esp32s3-web-led/               ← LED por navegador
│   ├── esp32s3-web-led.ino
│   ├── secrets.h.example
│   └── README.md
├── pruebas_perifericos/           ← sondas de hardware
│   ├── AudioTest/ · MicTest/ · TestMicro/ · TestPantalla/ · TestSonidoPlaca2/
│   ├── ScanPairs/                 (README.md)
│   └── panel_botones/botones_shield/
│
├── tools/
│   └── build_upload.ps1           ← compilar/subir cualquier proyecto
└── docs/
    ├── pinout.md                  ← mapa de pines verificado
    ├── roadmap.md                 ← plan de proyectos y protocolo del chatbot
    ├── img/                       ← diagramas LAFVIN y figuras de casos de uso
    └── herramientas_web/          ← utilidades web guardadas (ESP Tool, ESP Web Tools…)
```

---

## Convenciones

- **Una carpeta por proyecto directamente en la raíz**, con nombre descriptivo. Las únicas
  carpetas que no son proyectos son `tools/` y `docs/` (infraestructura compartida) y
  `pruebas_perifericos/` (sondas).
- **Cada proyecto lleva su propio `README.md`.** Cuando aplica, también `GUIA.md` (montaje y
  pruebas) y `ENTENDER.md` (explicación para defenderlo). Ver [Pendientes conocidos](#pendientes-conocidos)
  para las excepciones actuales.
- **Arduino**: el `.ino` va dentro de una carpeta del mismo nombre que el archivo.
- **ESP-IDF**: `CMakeLists.txt` + `main/` + `sdkconfig.defaults`.
- Los `build/` y `managed_components/` no se versionan.
- Los secretos no se versionan: se versiona la plantilla `.example`, que hay que copiar y rellenar.
- La numeración de fases y proyectos (`01`, `06`, `12`…) pertenece a [`docs/roadmap.md`](docs/roadmap.md);
  ese documento es la fuente de verdad del plan.
- Código con el checklist de optimización: sin `String` en rutas calientes, recursos en flash,
  sin `delay()` en `loop()`, `constexpr` y método HTTP explícito.

---

## Casos de uso

> **El patrón es siempre el mismo:** el dispositivo **mide**, **decide**, **envía** y **avisa**.
> Cambia el sensor y quién recibe el aviso; la arquitectura no cambia.
> Cada caso está redactado para explicarlo a una persona no técnica.

### Caso 1 — Cadena de frío (alimentos y farmacia)

![Monitoreo de cadena de frío](docs/img/caso-cadena-frio.png)

**En una frase.** Es un termómetro con internet que avisa al móvil antes de que el producto se dañe.

| Paso | Qué pasa | Analogía |
|---|---|---|
| **1. Se mide** | Un sensor toma la temperatura dentro de la cámara o el camión | El vigilante mira el termómetro |
| **2. Se decide** | El dispositivo compara: ¿está entre 2 y 8 °C? | Consulta la norma |
| **3. Se envía** | Manda la lectura por Wi‑Fi a una plataforma que guarda el historial con hora | Escribe en el cuaderno |
| **4. Se avisa** | Si sale del rango, llega un aviso al móvil en minutos | Llama por teléfono |

**La historia de una alerta**

| Hora | Temperatura | Qué pasa |
|---|---|---|
| 08:00 | 4,2 °C | Normal |
| 08:05 | 4,5 °C | Normal |
| **08:10** | **9,1 °C** | **Fuera de rango** |
| 08:11 | — | Aviso al encargado |
| 08:14 | — | Se cierra la puerta |
| 08:30 | 3,8 °C | Recuperado, con registro completo |

Sin el sistema, la subida se descubre horas después, al abrir la puerta: el lote ya está comprometido.

**Qué papel juega el proyecto.** `web_server` es el cerebro y el cuaderno: mide, compara y publica.
Hoy lo hace en una página local; en producción envía a la nube y la página local queda para el técnico.

**Para llevarlo al mundo real:** sensor calibrado · corriente y cobertura Wi‑Fi · plataforma con
historial · reglas (rango, tiempo, a quién avisar) · responsables de turno · registro para auditorías.

**Cómo se mide el éxito:** % de tiempo en rango · minutos hasta el aviso · minutos hasta la
corrección · merma evitada (kg y dinero) · auditorías sin observaciones.

---

### Caso 2 — OEE en una línea de producción

![Medición de OEE](docs/img/caso-oee.png)

**En una frase.** Es un contador automático de piezas que además detecta las paradas, para saber
cuánto produjo de verdad el turno.

| Paso | Qué pasa | Analogía |
|---|---|---|
| **1. Se cuenta** | Un sensor inductivo detecta cada pieza que pasa | El portero cuenta a los que entran |
| **2. Se mide** | El dispositivo calcula tiempo entre piezas y detecta paradas | Cronometra cada vuelta |
| **3. Se envía** | Publica piezas, ciclo y estado cada minuto | Anota en el parte |
| **4. Se calcula** | El tablero obtiene disponibilidad × rendimiento × calidad | El jefe cierra el turno |

**La historia de un turno**

| Hora | Dato | Qué pasa |
|---|---|---|
| 07:00 | Inicio | Arranca el turno |
| 10:02 | **Parada** | 6 minutos sin piezas |
| 10:08 | Reanuda | Vuelve la producción |
| 12:00 | 98 pzs/h | Por debajo del objetivo (120) |
| 14:00 | **OEE 82 %** | Se corrige el ritmo |
| 22:00 | Cierre | Turno cerrado con datos |

**Qué papel juega el proyecto.** El JSON de estado de `web_server` se convierte en el parte de
producción: piezas, ciclo y estado (`run` / `stopped`). La misma estructura, otro contenido.

**Para llevarlo al mundo real:** sensor inductivo en la línea · montaje fijo · umbrales de parada ·
integración con MES/SCADA · definición de turnos y objetivos.

**Cómo se mide el éxito:** OEE · piezas/hora · número y duración de paradas · MTBF · cumplimiento
del plan.

---

### Caso 3 — Mantenimiento predictivo

![Mantenimiento predictivo](docs/img/caso-mantenimiento.png)

**En una frase.** Es un "oído" que detecta que un rodamiento se está desgastando antes de que rompa.

| Paso | Qué pasa | Analogía |
|---|---|---|
| **1. Se mide** | Un sensor de vibración vigila el motor o la bomba | El mecánico pone la mano en la máquina |
| **2. Se compara** | El dispositivo compara con el umbral y la tendencia | "Esto suena distinto" |
| **3. Se envía** | Publica el valor y la alerta | Avisa al taller |
| **4. Se avisa** | Mantenimiento recibe una orden de trabajo | Se programa la visita |

**La historia de una degradación**

| Día | Vibración | Qué pasa |
|---|---|---|
| Lunes | 2,1 mm/s | Normal |
| Miércoles | 2,4 mm/s | Normal |
| Viernes | **3,8 mm/s** | Tendencia al alza |
| Sábado | **4,2 mm/s** | Alerta |
| Domingo | Cambio | Se sustituye el rodamiento |
| Lunes | 2,0 mm/s | Normal |

Una parada no planificada cuesta mucho más que un rodamiento y una visita programada.

**Qué papel juega el proyecto.** Publica la medida; la tendencia y el umbral se calculan en la
plataforma o en el propio dispositivo. El patrón de transporte es idéntico al de la cadena de frío.

**Para llevarlo al mundo real:** sensor (ADXL345 o piezoeléctrico) · montaje rígido · línea base
por máquina · umbrales por tipo de equipo · integración con el plan de mantenimiento.

**Cómo se mide el éxito:** MTBF · paradas no planificadas · coste de mantenimiento · vida útil del
rodamiento.

---

### Caso 4 — Eficiencia energética

![Eficiencia energética](docs/img/caso-energia.png)

**En una frase.** Es una pinza que mide cuánta corriente consume cada máquina y lo convierte en dinero.

| Paso | Qué pasa | Analogía |
|---|---|---|
| **1. Se mide** | Una pinza de corriente abraza el cable de la máquina | El contador de la casa |
| **2. Se calcula** | El dispositivo obtiene potencia y energía acumulada | Convierte amperios en kWh |
| **3. Se envía** | Publica consumo por línea y por turno | Anota el recibo |
| **4. Se compara** | El tablero compara con la línea base | Detecta el derroche |

**La historia de un día**

| Hora | Consumo | Qué pasa |
|---|---|---|
| 06:00 | 12 kW | Arranque |
| 10:00 | **18 kW** | Pico de demanda |
| 12:00 | 9 kW | Producción normal |
| 18:00 | 6 kW | Cierre |
| 22:00 | **3 kW** | Equipos en espera |
| 06:00 | 12 kW | Nuevo día |

El consumo que más cuesta es el de los equipos encendidos sin producir.

**Qué papel juega el proyecto.** Publica potencia y energía; el tablero las compara con la línea
base y con la tarifa.

**Para llevarlo al mundo real:** pinza SCT‑013 y calibración · tarifa eléctrica · línea base por
máquina · objetivos por turno.

**Cómo se mide el éxito:** kWh por unidad producida · pico de demanda · % de consumo en espera ·
ahorro mensual.

---

### Otros sectores donde aplica el mismo patrón

Agroindustria (humedad de suelo y riego) · logística (trazabilidad de activos) · retail (conteo de
personas) · edificios (HVAC, iluminación, acceso) · salud (ambiente de salas) · educación
(prototipos). Cambia el sensor y el destinatario; los cuatro pasos se mantienen.

### Cómo encaja el laboratorio

Cada proyecto aporta una pieza del patrón **medir → decidir → publicar → avisar**:

| Pieza | Proyecto |
|---|---|
| Medir y publicar (red + HTTP + JSON) | `web_server` |
| Ver sin depender de un servidor | `InfoDash` (pantalla) |
| Añadir imágenes | `web_camara`, `Camara_WebServer` |
| Hablar y oír | `ChatBot_ESP` |
| Actualizar en campo sin cable | `esp32s3-monitor` (OTA) |
| Actuar sobre una salida | `esp32s3-web-led` |
| Verificar el hardware antes de culpar al código | `Diagnostic_esp32`, `pruebas_perifericos` |

### De PoC a producción

Lo que hoy es un prototipo y lo que exige un despliegue real:

| Tema | PoC (este laboratorio) | Producción |
|---|---|---|
| Seguridad | AP con clave fija | TLS, credenciales por dispositivo, secure boot |
| Aprovisionamiento | AP + portal web | BLE/SoftAP con token, cero contacto |
| Actualizaciones | USB (y OTA local en `esp32s3-monitor`) | OTA firmada, por lotes y con rollback |
| Flota | 1 dispositivo | Inventario, telemetría, alertas |
| Protocolo | HTTP local | MQTT/HTTPS con broker y colas |
| Persistencia | RAM | NVS + búfer ante cortes de red |
| Energía | 5 V fijo | `deep sleep`, medición de consumo |
| Confiabilidad | — | watchdog, reintentos con backoff |

> **Nota para evaluación técnica:** la arquitectura y el patrón de código son reutilizables tal
> cual. No deben usarse en producción con credenciales de ejemplo ni sin TLS.

---

## Pendientes conocidos

Deuda detectada al auditar el repositorio. Se documenta aquí para no repetirla:

| # | Pendiente | Detalle |
|---|---|---|
| 1 | **Botones UP/DOWN sin verificar** | `docs/pinout.md` los da como pendientes; ninguna aplicación los usa todavía. La sonda `pruebas_perifericos/panel_botones` existe para cerrarlo |
| 2 | **Carpeta `ESP_Ollama/` en la raíz** | Contiene **solo** un `secrets.h` (distinto al de `ChatBot_ESP/ESP_Ollama`). El proyecto real está en `ChatBot_ESP/ESP_Ollama/`. Es un residuo |
| 3 | **Documentación de las sondas** | Solo `ScanPairs` tiene README; las otras seis se explican únicamente en la cabecera del `.ino`. `pruebas_perifericos/` no tiene README índice |
| 4 | **Solapamiento de sondas de audio** | `TestMicro` es un subconjunto de `ScanPairs`; `TestSonidoPlaca2` subsume `AudioTest` + `MicTest` en la placa 2 |
| 5 | **Anidamiento de `panel_botones`** | Quedó como `panel_botones/botones_shield/`, contra sus hermanas (`<Nombre>/<Nombre>.ino`) |

---

## Licencia

[MIT](LICENSE) © 2026 Edwin Quintero.

**Excepción — Apache‑2.0.** `Camara_WebServer/` deriva del ejemplo oficial `CameraWebServer` de
Espressif. Sus archivos `app_httpd.cpp`, `camera_index.h` y `camera_pins.h` son originales de
Espressif y siguen bajo **Apache License 2.0**; las modificaciones de este repositorio sobre esa
carpeta mantienen la misma licencia. La cabecera de
[`app_httpd.cpp`](Camara_WebServer/app_httpd.cpp) conserva el aviso original.

El resto del contenido es MIT: los firmwares de `web_server`, `InfoDash`, `Diagnostic_esp32`,
`esp32s3-monitor`, `esp32s3-web-led`, `ChatBot_ESP` y las sondas de `pruebas_perifericos`.

> `ChatBot_ESP/Xiaozhi` solo contiene documentación sobre un firmware de terceros
> ([xiaozhi-esp32](https://github.com/78/xiaozhi-esp32), MIT); ese código no se distribuye aquí.
