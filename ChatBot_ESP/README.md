# ChatBot_ESP — asistentes de voz y texto sobre ESP32-S3

Cuatro implementaciones de chatbot sobre el mismo kit **LAFVIN AI Chatbot** (ESP32-S3 N16R8 +
ES8311 + ES7210 + altavoz). No son variantes del mismo firmware: cambian **dónde corre el
modelo** y **qué transporta el enlace** (voz, texto o ambos).

```
ChatBot_ESP/
├── README.md                      ← este documento
├── Xiaozhi/                       firmware de terceros + 8 documentos (sin código propio)
│   ├── 01-hardware.md … 06-alimentacion-autonoma.md
│   └── anexos/
├── ESP_Ollama/                    sketch Arduino + servidor Python en el PC
│   ├── ESP_Ollama.ino             firmware de la placa
│   ├── Iniciar_Atlas.bat          lanzador de doble clic
│   ├── pc_server/                 satellite.py + modelo Vosk (58 MB, no versionado)
│   └── secrets.h(.example)
└── Gemini/
    ├── APISERIAL/                 chat de texto por monitor serie
    └── APISERIAL_LIVE/            voz a voz con Gemini Live
```

## Tabla de decisión

| Implementación | Carpeta | Modelo corre en | Entrada | Internet | Latencia | Estado |
|---|---|---|---|---|---|---|
| **Xiaozhi** | `Xiaozhi/` | nube pública de Xiaozhi | voz | sí | ~1–2 s | ✅ funcionando (2026-11-20) |
| **ESP_Ollama** | `ESP_Ollama/` | tu PC: Atlas + Ollama `lfm3-omni:2b` | voz | **no** (solo LAN) | **~2,1 s medido** | ✅ bucle completo con voz real |
| **Gemini Live** | `Gemini/APISERIAL_LIVE/` | Google, WebSocket `gemini-*-live` | voz | sí | sin medir | ⚠️ compila; sesión real sin probar |
| **Gemini serial** | `Gemini/APISERIAL/` | Google, `gemini-3.1-flash-lite` | texto por USB | sí | segundos | sin registro de prueba en el repo |

### Cuál elegir

- **Quieres hablar y olvidarte del PC** → Xiaozhi. Es el único que arranca solo con WiFi; el
  precio es depender de un servicio gratuito de terceros, con acuerdo **solo para aprendizaje**.
- **Quieres privacidad, español bueno y coste cero** → ESP_Ollama. La placa solo mueve audio;
  el modelo vive en tu PC y no sale de la red local. Requiere PC encendido y el `.bat` abierto.
- **Quieres voz sin montar nada en el PC** → Gemini Live. Una API key y listo; el audio va a
  Google y la sesión aún no está verificada en esta placa.
- **Solo quieres probar un LLM desde la placa** → Gemini serial. Sin audio, sin HTTPS pesado,
  útil para validar WiFi, TLS y ArduinoJson.

---

## Hardware común

Pinout verificado en [`../docs/pinout.md`](../docs/pinout.md). El módulo de audio necesita
**5 V** (la pantalla de otros proyectos usa 3,3 V: no confundirlos).

| Señal | GPIO | Señal | GPIO |
|---|---|---|---|
| I²C SDA | 1 | I²S MCLK | 38 |
| I²C SCL | 2 | I²S BCLK | 14 |
| I²S DIN (mic) | 12 | I²S WS (LRCK) | 13 |
| I²S DOUT (altavoz) | 45 | PA_EN (amplificador) | 48 |

| Códec | Dirección I²C |
|---|---|
| ES8311 (DAC) | `0x18` (por defecto) |
| ES7210 (ADC, 2 micrófonos) | `0x41` (7 bits) |

`PA_EN` queda alto por hardware en esta revisión: el amplificador siempre está habilitado y
puede oírse un siseo de fondo sin audio.

Puertos USB-C: el **nativo** aparece como `USB JTAG/serial debug unit` (COM7 aquí), el
**CH343** como `USB-Enhanced-SERIAL CH343` (COM5). Para flashear y ver logs, el nativo.

## Entorno común

| Herramienta | Versión | Nota |
|---|---|---|
| Arduino IDE | 2.x | ESP32S3 Dev Module |
| Core esp32 | **3.x** | con 2.x no compilan `i2s_chan_handle_t` ni `I2S_MCLK_MULTIPLE_256` |
| ArduinoJson | 7.x | Gemini serial y Live |
| WebSockets (Markus Sattler) | 2.x | Gemini Live |

> `tools/build_upload.ps1` usa un FQBN fijo con **PSRAM deshabilitada** y partición *default*.
> Sirve para `Gemini/APISERIAL`, **no** para `ESP_Ollama` ni `APISERIAL_LIVE`, que exigen
> `PSRAM=opi` y `Huge APP`. Para esos dos, compila con `arduino-cli` y el FQBN de su sección.

---

# 1 · Xiaozhi — asistente en la nube

Firmware open source [xiaozhi-esp32](https://github.com/78/xiaozhi-esp32) (MIT) más el servicio
en la nube. **En este repo no hay código**: solo la documentación de puesta en marcha.

**En el chip:** captura I²S, reproducción, compresión, palabra de activación, WiFi y WebSocket.
**En la nube:** STT, LLM, TTS y el rol del agente. Por eso cabe en 8 MB de PSRAM.

## Arranque rápido (si ya está vinculado)

1. Conecta USB o un cargador de 5 V.
2. Espera ~20 s.
3. Pulsa **BOOT**, o di **"Hi ESP"**.
4. Habla en español.

No hace falta PC ni consola: solo WiFi **2.4 GHz con internet**.

## Documentación

| Documento | Contenido |
|---|---|
| [`Xiaozhi/01-hardware.md`](Xiaozhi/01-hardware.md) | Componentes, pinout verificado y cableado |
| [`Xiaozhi/02-instalacion-software.md`](Xiaozhi/02-instalacion-software.md) | De cero a hablar, paso a paso |
| [`Xiaozhi/03-operacion.md`](Xiaozhi/03-operacion.md) | Uso diario, activación, configuración |
| [`Xiaozhi/04-solucion-problemas.md`](Xiaozhi/04-solucion-problemas.md) | Fallos reales y su arreglo |
| [`Xiaozhi/05-arquitectura.md`](Xiaozhi/05-arquitectura.md) | Reparto chip/nube y alternativas de autoalojamiento |
| [`Xiaozhi/06-alimentacion-autonoma.md`](Xiaozhi/06-alimentacion-autonoma.md) | Batería, autonomía y medición de consumo |
| [`Xiaozhi/anexos/audio-test.md`](Xiaozhi/anexos/audio-test.md) | Pruebas de altavoz y micrófono |
| [`Xiaozhi/anexos/checklist.md`](Xiaozhi/anexos/checklist.md) | Checklist imprimible |

## Recursos oficiales

| Recurso | Para qué |
|---|---|
| [Tutorial LAFVIN](https://lafvin-ai-chatbot.readthedocs.io/en/latest/Tutorial/4.xiaozhi_ai.html) | Cuenta, agente, flasheo y código de 6 dígitos |
| [Consola Xiaozhi](https://xiaozhi.me/console) | Agentes y dispositivos |
| [LAFVIN Web Flasher](https://lafvintech.github.io/Lafvin_Web_Flasher/) | Grabación del firmware (Chrome/Edge) |
| [xiaozhi-esp32-server](https://github.com/xinnan-tech/xiaozhi-esp32-server) | Servidor autoalojado (MIT) |
| [ESP-SR WakeNet](https://docs.espressif.com/projects/esp-sr/en/latest/esp32s3/wake_word_engine/README.html) | Cómo funciona la palabra de activación |

## Límites

| Límite | Consecuencia |
|---|---|
| Depende de internet y de un servicio gratuito | Puede ir lento, cambiar o desaparecer |
| Acuerdo solo para aprendizaje | No válido para uso comercial |
| Tu voz sale de casa | Se procesa en servidores de terceros |
| Wake word en inglés | "Hi ESP" fijo; la alternativa es el botón |

**Antes de flashear otro sketch**: subir cualquier otro firmware borra el de Xiaozhi y su tabla
de particiones. El dispositivo desaparece de la nube y hay que volver a flashearlo y obtener un
código de 6 dígitos nuevo.

---

# 2 · ESP_Ollama — satélite de voz local

La placa es **micrófono y altavoz** de Atlas, que sigue ejecutándose en el PC. No se ejecuta
ningún modelo en el chip.

```
   ┌──────────────────────┐        WiFi         ┌──────────────────────────────┐
   │  ESP32-S3 N16R8      │◄───────────────────►│  PC                          │
   │  ES7210 (micrófono)  │  PCM16 16 kHz  →    │  satellite.py                │
   │  ES8311 (DAC)        │  ←  PCM16 16 kHz    │  ├─ palabra «atlas» (Vosk)   │
   │  WebSocket           │                     │  └─ Ollama lfm3-omni:2b      │
   └──────────────────────┘                     └──────────────────────────────┘
```

## Por qué el modelo no va en la placa

| Dato | Valor |
|---|---|
| LFM3-Omni-2B en Q4 | ~1–2 GB |
| PSRAM del N16R8 | 8 MB |
| Diferencia | ~250× menos memoria |

Aunque cupiera: ~3,46 GFLOP por token y 0,2–0,5 GFLOP/s en el S3 → 7–17 s por token.

## Cómo se usa

1. Doble clic en **`ESP_Ollama/Iniciar_Atlas.bat`**.
2. Espera el saludo por el altavoz de la placa.
3. Di **«Atlas, ¿qué hora es?»** — palabra y pregunta en la misma frase.
4. Responde por el altavoz y vuelve a esperar la palabra.

Sin la palabra no transcribe ni responde.

## Qué reutiliza de Atlas

Importa el paquete `atlas-local-voice` **en modo lectura** (no modifica nada):

| De `atlas-local-voice` | Para qué |
|---|---|
| `core.config.load_settings` | modelo, voz, prompt, VAD, historial |
| `llm.client.VoiceClient` | ASR, chat en streaming, TTS |
| `audio.dialog.ContinuousDetector` | detección de turno con suelo adaptativo |
| `core.audio_utils.wav_to_pcm` | WAV con cabecera de tamaño falsa |
| `core.text_utils.to_speech_text` | limpiar markdown antes de sintetizar |

Lo propio de este proyecto es el **transporte**: WebSocket, remuestreo 24k→16k, corte por
frases y vigilancia de la placa.

## Palabra de activación

Se detecta **en el PC** con [Vosk](https://alphacephei.com/vosk/) (modelo español pequeño,
~57 MB, sin conexión ni claves). Los modelos de wake word del ESP32 (WakeNet, microWakeWord) no
incluyen «Atlas»: WakeNet trae nombres fijos y los personalizados son de pago; microWakeWord
exige entrenar.

Contrapartida honesta: **la placa envía micrófono siempre** (32 KB/s en LAN); la palabra decide
si merece respuesta, no si se transmite.

Tres decisiones que costaron encontrar:

| Decisión | Motivo |
|---|---|
| Reconocimiento libre, no gramática cerrada | Con gramática `["atlas","[unk]"]` Vosk forzaba la palabra: «buenos días cómo estás» → «atlasatlas atlas» |
| Coincidencia difusa (subcadena + similitud ≥ 0,8) | Devuelve `atla`, `atlás`, `atlass`; un patrón exacto solo acierta con la ese final |
| Pre-roll de 1,6 s | Vosk avisa con ~400 ms de retraso; sin ese audio se perdía el inicio de la pregunta |

| Opción | Por defecto | Para qué |
|---|---|---|
| `--wake PALABRA` | `atlas` | cambiar la palabra |
| `--wake ""` | — | desactivarla: escucha permanente |
| `--wake-gain N` | `1.0` | amplificar antes de Vosk; si el micrófono es bajo, prueba `3` |
| `--wake-timeout S` | `12` | segundos para preguntar tras la palabra |
| `--vosk-model RUTA` | `pc_server/models/vosk-model-small-es-0.42` | otro modelo |

Con `--verbose`, cada transcripción de Vosk se imprime como `[vosk] oigo: 'atla'`. Si nunca
aparece con voz normal, sube `--wake-gain`.

Descargar el modelo:

```powershell
cd ChatBot_ESP\ESP_Ollama\pc_server
mkdir models -Force
Invoke-WebRequest "https://alphacephei.com/vosk/models/vosk-model-small-es-0.42.zip" -OutFile "$env:TEMP\vosk.zip"
Expand-Archive "$env:TEMP\vosk.zip" models
```

## Protocolo

| Dirección | Tipo | Contenido |
|---|---|---|
| placa → PC | binario | PCM16 mono 16 kHz, bloques de 1024 B (32 ms) |
| placa → PC | texto | `{"type":"hello","rate":16000}` |
| PC → placa | binario | PCM16 mono 16 kHz, tramas de 2048 B (64 ms) |
| PC → placa | texto | `greeting` · `heard` · `turn_end` · `error` · `rearm` |

Sin base64 ni JSON en el camino de audio: 32 KB/s por sentido, muy por debajo del límite de
15 KB por trama de la librería WebSockets.

Secuencia:

1. La placa envía micrófono mientras no esté sonando.
2. El PC busca «atlas»; sin ella, descarta el audio.
3. Al oírla, siembra el detector con los 1,6 s previos y espera la pregunta.
4. Transcribe y pide respuesta en streaming, **cortando por frases**: sintetiza la frase 1
   mientras el modelo genera la 2.
5. `turn_end`; la placa reabre el micrófono cuando termina el buffer.

## Rearme automático

Fallo real: la placa podía quedarse con audio en el buffer y dejar de enviar micrófono para
siempre (asistente sordo). El PC lo detecta y lo arregla sin tocar el firmware:

- Vigilante cada 2 s; si lleva **6 s** sin micrófono y no está sonando, manda `rearm`.
- La placa vacía la salida, quita el silencio y limpia el RX.
- Máximo un rearme cada 10 s.

## Instalación

```powershell
conda activate ollama_voice
python -m pip install -r pc_server/requirements.txt
python -c "import websockets, httpx, numpy, vosk; print('ok')"
ollama show lfm3-omni:2b        # debe listar audio y speech
```

Firewall (sin esto la placa no conecta y el síntoma es un bucle de reintentos sin error):

```powershell
New-NetFirewallRule -DisplayName "Atlas satelite" -Direction Inbound -LocalPort 8765 -Protocol TCP -Action Allow
```

IP del PC: `ipconfig`, adaptador **Wi-Fi** (ignora adaptadores virtuales tipo `192.168.56.1`).
Luego en `secrets.h`:

```c
constexpr char WIFI_SSID[]     = "TU_RED_2_4GHZ";   // el S3 no ve 5 GHz
constexpr char WIFI_PASSWORD[] = "TU_CLAVE";
constexpr char PC_HOST[]       = "192.168.1.100";   // IPv4 del PC, nunca localhost
constexpr uint16_t PC_PORT     = 8765;
```

Ajustes del IDE:

| Ajuste | Valor |
|---|---|
| Board | `ESP32S3 Dev Module` |
| **PSRAM** | **`OPI PSRAM`** |
| Flash Size | `16MB (128Mb)` |
| **Partition Scheme** | **`Huge APP (3MB No OTA/1MB SPIFFS)`** |
| USB CDC On Boot | `Enabled` |
| Upload Speed | `921600` |

Compilar (la barra de título debe decir `ESP_Ollama`):

```powershell
arduino-cli compile -b "esp32:esp32:esp32s3:PartitionScheme=huge_app,PSRAM=opi,FlashSize=16M,CDCOnBoot=cdc" ChatBot_ESP/ESP_Ollama
```

| Recurso | Uso |
|---|---|
| Programa | 1.098.307 B (34 % de 3 MB) |
| RAM global | 51.948 B (15 %) |

## Lanzador

`Iniciar_Atlas.bat` comprueba: Python de `ollama_voice`, puerto 8765 libre, Ollama en 11434
(si no responde, **lo arranca** y espera 30 s), y muestra la IPv4 del Wi-Fi. Aplica
`OLLAMA_KEEP_ALIVE=30m` y `VA_VAD_SILENCE=0.8` antes de lanzar `satellite.py --greet --verbose`.

- La placa reconecta sola cada 3 s: no hay que reiniciarla al abrir el servidor.
- `--wake-gain 3`, etc. se pasan tal cual: `Iniciar_Atlas.bat --wake-gain 3`.
- Al cerrar Atlas, el Ollama que arrancó el `.bat` sigue vivo (el modelo queda caliente).

## Diagnóstico

En el PC:

| Prefijo | Significado |
|---|---|
| `[+]` / `[-]` | placa conectada / desconectada |
| `[mic]` | primer bloque de micrófono |
| `[w]` | palabra de activación |
| `[vosk]` | lo que Vosk cree oír (con `--verbose`) |
| `[v]` | turno cerrado y su duración |
| `[u]` / `[r]` | transcripción / respuesta |
| `[a]` | audio enviado y primer audio |
| `[dbg]` | nivel recibido y texto de Vosk cada 5 s |
| `[!]` | aviso o error |

En la placa (115200): `[I2C] ES8311=si ES7210=si`, `[psram] buffer 1024 KB`,
`[audio] codecs listos a 16 kHz`, `[wifi] IP … RSSI …`, `[ws] conectado al PC`, y `[est]` cada
2 s con `mic env`, `nivel`, `play`, `buf`, `mute`, `heap`.

`[est]` es la línea clave: si hablas y `nivel` no sube de ~50, la placa no te oye.

## Latencia medida (modelo caliente)

| Etapa | Tiempo |
|---|---|
| Silencio para cerrar turno | 0,8 s |
| ASR | 0,20 s |
| Primer token | 0,12 s |
| Primer audio (TTS de la frase 1) | 0,70 s |
| Colchón de la placa | 0,30 s |
| **Total desde que callas** | **~2,1 s** |

Al terminar de hablar, la placa tarda 0,76 s en reabrir el micrófono (512 ms de DMA + 250 ms
contra el eco); si empiezas antes, se pierde la palabra.

## Problemas

| Síntoma | Causa |
|---|---|
| `[ws] desconectado` en bucle | firewall, IP equivocada o red distinta |
| Conecta y saluda pero no reacciona | micrófono bajo → `--wake-gain 3`; o hablas durante el mute |
| `[vosk] oigo:` vacío | nivel muy bajo; mira `nivel` en `[est]` |
| `[u]` vacío | el ASR no entendió; habla más cerca |
| Se oye entrecortado | WiFi débil; RSSI mejor de −65 dBm |
| `[!] sin PSRAM` | PSRAM mal configurada en el IDE |
| `[I2C] ES8311=NO` | módulo sin 5 V o SDA/SCL mal |
| El saludo no suena | `greeting` vacío en la configuración |

## Limitaciones

Sin barge-in (el micrófono se cierra mientras suena el altavoz), sin herramientas web, una
sesión a la vez, canal izquierdo del micrófono, IP fija en `secrets.h`, y el techo del ASR es
el modelo pequeño («Atla» en vez de «Atlas»).

## Verificado

Servidor importando el `atlas` real; remuestreador con fase continua; detector 6/6 incluyendo
negativos; difusa acepta `atla`/`atlás`/`atlass` y rechaza `atlanta`; pre-roll con transcripción
correcta de 3,36 s; firmware compila con PSRAM OPI y `Huge APP`; bucle completo con voz real,
primer audio ~1 s tras el cierre del turno.

---

# 3 · Gemini

Dos sketches independientes contra la API de Google. **No comparten código**: uno es texto por
puerto serie y el otro voz por WebSocket.

## 3.1 · APISERIAL — texto por monitor serie

Cliente mínimo: escribes por el monitor serie y recibes la respuesta, con memoria de los
últimos 4 turnos.

- Historial de 4 turnos (pregunta + respuesta) en RAM.
- Instrucción de sistema: español, breve, texto plano.
- JSON con ArduinoJson 7 (sin concatenar cadenas), solo se procesa el campo de texto.
- TLS reutilizado, timeout configurable, reconexión WiFi.
- API key en el header `x-goog-api-key`, no en la URL.

### Instalación

1. La carpeta debe llamarse `APISERIAL`, igual que el `.ino`.
2. Core esp32 3.x + ArduinoJson 7.x.
3. API key en [Google AI Studio](https://aistudio.google.com/apikey).
4. `secrets.h.example` → `secrets.h` con SSID, clave y `GEMINI_API_KEY`.
5. Subir. Monitor serie a **115200**, terminador **"Nueva línea"**.

### Uso

```
Escribe tu pregunta (/reset borra el historial):
¿Cuál es la capital de Colombia?
Gemini: La capital de Colombia es Bogotá.
```

### Configuración (`APISERIAL.ino`)

| Constante | Por defecto | Efecto |
|---|---|---|
| `kUrl` | `gemini-3.1-flash-lite` | endpoint y modelo |
| `kSystemPrompt` | español, máx. 3 frases | tono |
| `kTimeoutMs` | 15000 | espera máxima |
| `kMaxTokens` | 1024 | longitud de respuesta |
| `kMaxMessages` | 8 (4 turnos) | contexto; más = más RAM |

### Problemas

| Síntoma | Causa |
|---|---|
| `exec: "cmd": executable file not found` al compilar | `Path` sin `C:\Windows\System32` |
| `secrets.h: No such file` | falta copiar la plantilla |
| `'JsonDocument' does not name a type` | ArduinoJson < 7 |
| No responde | terminador de línea incorrecto |
| `400` / `403` | API key inválida o sin permisos |
| `404` | modelo inexistente; ajusta `kUrl` |
| `429` | cuota excedida |
| `(respuesta vacía)` | tokens agotados o respuesta bloqueada |

### Seguridad

`client.setInsecure()`: cifrado sin validar el servidor. Aceptable en red propia; para
desplegar, carga el certificado raíz de Google. Todo lo escrito va a Google. El historial vive
en RAM y se pierde al reiniciar. Las credenciales se compilan en el firmware.

### Límites

Una conversación a la vez, sin persistencia, sin reintentos ante 429/5xx.

## 3.2 · APISERIAL_LIVE — voz a voz con Gemini Live

Se llama **Atlas**. Hablas por el micrófono, el audio viaja a Gemini y vuelve como voz.

| Aspecto | Estado |
|---|---|
| Código | ✅ unificado |
| Compila | ✅ 1.106.607 B flash · 82.532 B RAM, sin advertencias |
| **Sesión real con Gemini** | ⏳ pendiente en la placa |

Nació de un sketch para ESP32 clásico con INMP441 + MAX98357A, inservible aquí: usaba GPIO
26/27/32/33/34 (flash y PSRAM en el S3), otro hardware y sin init de códecs por I²C. El
original queda en la carpeta como `.txt` para no tener dos sketches.

### Hardware

| Señal del módulo | GPIO |
|---|---|
| SDA / SCL | 1 / 2 |
| MCLK | 38 |
| BCLK | 14 |
| WS | 13 |
| DIN (mic) | 12 |
| DOUT (altavoz) | 45 |
| PA_EN | 48 |

### Software

1. Core esp32 **3.x** (con 2.x no compila).
2. Librerías: ArduinoJson 7.x y WebSockets 2.x.
3. `secrets.h` con SSID, clave y `GEMINI_API_KEY`.

| Ajuste del IDE | Valor |
|---|---|
| Board | `ESP32S3 Dev Module` |
| CPU | 240 MHz |
| Flash | `QIO 80MHz`, `16MB (128Mb)` |
| **PSRAM** | **`OPI PSRAM`** |
| **Partition** | **`Huge APP (3MB No OTA/1MB SPIFFS)`** o Custom |
| USB CDC On Boot | `Enabled` |
| Upload | 921600 |

El sketch ocupa ~1,1 MB y la partición por defecto da 1,31 MB: 84 %, sin margen. `Huge APP`
da 3 MB. El puerto nuevo al conectar la placa es el correcto (nativo o CH343 según el
conector).

```powershell
arduino-cli compile -b "esp32:esp32:esp32s3:PartitionScheme=huge_app,PSRAM=opi,FlashSize=16M,CDCOnBoot=cdc" ChatBot_ESP/Gemini/APISERIAL_LIVE
```

### Arquitectura

```
ES7210 (mic) → I²S → ESP32-S3 → WebSocket TLS → Gemini Live (STT+LLM+TTS)
ES8311 (DAC) ← I²S ← ESP32-S3 ← audio 24 kHz (remuestreado a 16 kHz)
```

**El detalle que condiciona todo:** micrófono y altavoz comparten MCLK, BCLK y WS. Hay **un solo
canal full-duplex a 16 kHz**. Gemini recibe 16 kHz pero devuelve 24 kHz, así que la salida se
remuestrea por interpolación lineal. Pérdida pequeña en voz; evita dos relojes en los mismos
pines.

Flujo: `setup` con modelo y personalidad → `setupComplete` → micrófono continuo en bloques de
512 muestras (32 ms) en base64 → respuestas decodificadas al I²S.

**Anti-eco:** 500 ms de mute tras reproducir. Es un parche, no cancelación real; si hay eco,
sube `MUTE_MS`.

### Personalidad

En la constante `SETUP`: máximo 2–3 frases, sin markdown ni listas, no saludar en cada turno,
humor solo si encaja, pedir repetir si no entiende, solo el paso actual en tareas.

### Primera interacción

**No hay saludo**: Gemini Live espera audio de entrada.

| Tiempo | Monitor |
|---|---|
| ~0,5 s | `[I2C] ES8311=si ES7210=si` |
| ~0,6 s | `[audio] codecs listos a 16 kHz` |
| 0,6–4 s | `[WiFi]......` → `IP 192.168.x.x` |
| 4–7 s | `[WS] conectado, enviando setup` |
| 5–9 s | `[Sesion lista] Habla con Gemini` |

### Diagnóstico

| Síntoma | Causa |
|---|---|
| `[I2C] ES8311=NO` | módulo sin 5 V; revisar SDA=1, SCL=2 |
| `ERROR: no se pudo iniciar I2S` | conflicto de pines o PSRAM mal configurada |
| Se queda en `[WiFi]....` | SSID/clave o red de 5 GHz |
| `[WS] desconectado` en bucle | key inválida, modelo inexistente o sin internet |
| Mucho eco | subir `MUTE_MS` |
| Se corta a los segundos | alimentación insuficiente (picos del amplificador) |

El sketch pide `models/gemini-3.8-live`. Los nombres cambian: si la API lo rechaza, su error
lista los disponibles; ajusta `SETUP`.

### Límites

Sesión sin ejecutar, remuestreo 24k→16k, un solo micrófono, sin cancelación de eco real, sin
validación de certificado TLS y API key en texto plano.

---

## Secretos y control de versiones

| Archivo | Estado |
|---|---|
| `ESP_Ollama/secrets.h` | credenciales reales — **no versionar** |
| `Gemini/APISERIAL/secrets.h` | idem |
| `Gemini/APISERIAL_LIVE/secrets.h` | idem |
| `ESP_Ollama/pc_server/models/` | 57 MB del modelo Vosk — **no versionar** |

`.gitignore` de `ESP_Ollama` excluye `secrets.h`, `.env*`, `*.key`, `*.pem`, `pc_server/models/`,
`__pycache__/`, `.venv/`, `build/`, `*.bin`, `*.elf`, `*.map`, `*.log`, `*.wav`, `Thumbs.db`,
`.vscode/`, `.DS_Store`.

> `Gemini/APISERIAL/` tiene un archivo llamado `gitignore` (sin punto): no excluye nada hasta
> que se renombre a `.gitignore`.

## Qué no está probado

- Sesión real de `APISERIAL_LIVE` contra Gemini Live.
- `barge-in`, varios dispositivos simultáneos y herramientas web en ESP_Ollama.
- `APISERIAL` no tiene registro de prueba en el repositorio.
