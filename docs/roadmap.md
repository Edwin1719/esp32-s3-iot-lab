# Hoja de ruta de proyectos

Plan de proyectos con el material disponible, en orden de dificultad creciente. Cada proyecto
añade **una capacidad nueva** y reutiliza lo anterior.

---

# Proyecto estrella — Chatbot de voz en tiempo real (semana próxima)

## 1. Objetivo

Hablar con el dispositivo y que responda con voz, en español, con **menos de 2 segundos** de
latencia percibida, usando el micrófono, el altavoz y el códec del kit.

**Criterio de éxito:** una conversación de 3 turnos seguidos sin tocar el portátil, con
interrupción (puedes hablar mientras responde) y sin reinicios.

## 2. Arquitectura

```
┌──────────┐   I²S    ┌─────────────┐   Wi-Fi   ┌──────────────────┐
│ Micrófono│─────────►│  ESP32-S3   │──────────►│ OpenAI Realtime  │
│ (ES7210) │          │  (cliente)  │◄──────────│ gpt-realtime-2.1 │
└──────────┘          └──────┬──────┘   WSS     └──────────────────┘
                             │ I²S
                      ┌──────▼──────┐
                      │ Altavoz     │
                      │ (ES8311)    │
                      └─────────────┘
```

El ESP32 **no procesa el lenguaje**: captura audio, lo envía y reproduce la respuesta. Toda la
inteligencia está en la nube.

## 3. Decisión: dos fases (coste primero)

| Opción | Latencia | Coste estimado | Complejidad | Veredicto |
|---|---|---|---|---|
| **A. Pipeline** (STT + LLM + TTS) | 2–4 s | **~0,003–0,04 USD/min** | Media | ✅ **Fase 1** |
| **B. OpenAI Realtime mini** | ~1,5 s | ~0,08 USD/min | Media | Fase 2 (opcional) |
| **B'. OpenAI Realtime 2.1** | ~1,2 s | ~0,25 USD/min | Media | Solo demo |
| DeepSeek solo | — | — | — | ❌ No tiene audio |
| LLM local en el chip | — | 0 | — | ❌ No cabe |

### 3.1 Coste real por conversación (estimación)

Supuestos: 3 min por conversación (2 min habla el usuario, 1 min responde).
Tokens de audio ≈ 25/s de entrada y 50/s de salida.

| Arquitectura | Por conversación (3 min) | 100 conversaciones |
|---|---|---|
| Realtime 2.1 | ~0,29 USD | ~29 USD |
| Realtime 2.1 mini | ~0,09 USD | ~9 USD |
| Pipeline + Whisper API + TTS de OpenAI | ~0,04 USD | ~4 USD |
| Pipeline + Whisper API + TTS gratis | ~0,006 USD | ~0,60 USD |
| **Pipeline todo local (faster-whisper + Piper + DeepSeek)** | **~0,0002 USD** | **~0,02 USD** |

Tarifas verificadas: [OpenAI](https://developers.openai.com/api/docs/pricing) ·
[DeepSeek](https://api-docs.deepseek.com/quick_start/pricing).
DeepSeek Flash: 0,15 USD/M entrada y 0,60 USD/M salida (off-peak); una conversación cuesta
menos de 0,001 USD. Whisper: 0,006 USD/min; `gpt-4o-mini-transcribe`: 0,003 USD/min.

**Decisión:** empezar por **A** (barata y simple) y subir a **B** solo si la latencia no convence.

### 3.2 Fase A — cómo funciona

```
Mic → ESP32 (WAV 16 kHz) → HTTP POST → PC (Python)
                                          ├─ STT: faster-whisper (local) o Whisper API
                                          ├─ LLM: DeepSeek (deepseek-flash)
                                          └─ TTS: Piper (local) o Edge TTS
                                       ← WAV ←
Altavoz ← ESP32
```

- El ESP32 **solo graba y reproduce**: no necesita PSRAM ni ESP-IDF.
- El PC hace el trabajo pesado; sin servidor en la nube ni contenedores.
- Coste casi cero y privacidad total si todo es local.
- El botón BOOT sirve como **push-to-talk** (mantener para hablar).

> El protocolo detallado de la fase A está en la sección 4 bis. La sección 4 (WebSocket)
> describe la fase B, por si se decide subir de nivel.

## 4. Protocolo (WebSocket, interfaz GA)

Referencia: [Realtime API — WebSocket](https://developers.openai.com/api/docs/guides/voice-websockets)
y [eventos de cliente](https://developers.openai.com/api/reference/resources/realtime/client-events).

### 4.1 Conexión

```
wss://api.openai.com/v1/realtime?model=gpt-realtime-2.1
Authorization: Bearer <OPENAI_API_KEY>
OpenAI-Safety-Identifier: <id-hash>   (opcional)
```

- Sin cabecera `OpenAI-Beta` (eso era la beta; la interfaz GA ya no la usa).
- El servidor responde con `session.created`.

### 4.2 Configurar la sesión

```json
{
  "type": "session.update",
  "session": {
    "type": "realtime",
    "instructions": "Eres un asistente breve y claro. Responde en español.",
    "audio": {
      "input": {
        "format": { "type": "audio/pcm", "rate": 24000 },
        "turn_detection": {
          "type": "server_vad",
          "threshold": 0.5,
          "prefix_padding_ms": 300,
          "silence_duration_ms": 500
        }
      },
      "output": {
        "format": { "type": "audio/pcm", "rate": 24000 },
        "voice": "marin"
      }
    }
  }
}
```

### 4.3 Enviar audio

```json
{ "type": "input_audio_buffer.append", "audio": "<base64 PCM16>" }
```

- PCM16 mono, 24 kHz, **muestras completas** (longitud par en bytes).
- Chunks de **20 ms** = 960 bytes → ~1,28 KB en base64.
- Con `server_vad` no hace falta `commit`: el servidor detecta el turno.

### 4.4 Recibir

| Evento | Contenido |
|---|---|
| `response.output_audio.delta` | Audio de respuesta (base64 PCM16) |
| `response.output_audio_transcript.delta` | Texto de lo que dice |
| `response.output_text.delta` | Texto (modo texto) |
| `input_audio_buffer.speech_started` / `stopped` | El usuario empieza/termina de hablar |
| `response.done` | Fin de la respuesta |
| `error` | Error con `code` y `message` |

### 4.5 Interrupción (barge-in)

Al recibir `input_audio_buffer.speech_started` mientras suena una respuesta:

1. Enviar `{"type":"response.cancel"}`.
2. Vaciar la cola de reproducción y el buffer I²S.
3. Seguir enviando audio del micrófono.

### 4.6 Cierre

Enviar `session.close` (si aplica) y cerrar el socket. Registrar el uso final.

## 4 bis. Protocolo de la fase A (HTTP)

Mucho más simple que WebSocket: una petición y una respuesta por turno.

### Petición del ESP32

```
POST http://<IP-del-PC>:8000/chat
Content-Type: audio/wav
Content-Length: <n>

<WAV: PCM16 mono 16 kHz, hasta 10 s>
```

### Respuesta del servidor

```
200 OK
Content-Type: audio/wav
X-Transcript: <texto URL-encoded de lo que dijo el usuario>
X-Reply: <texto URL-encoded de la respuesta>

<WAV: PCM16 mono 16 kHz de la respuesta>
```

- El texto va en **cabeceras** (no en el cuerpo) para no mezclarlo con el audio.
- El ESP32 **reproduce el WAV en streaming** hacia I²S: no lo guarda entero.
- Si algo falla: `4xx/5xx` y el ESP32 dice "no te entendí" o reintenta una vez.

### Servidor (PC, Python)

```
FastAPI
  ├─ /chat → faster-whisper (STT) → DeepSeek (LLM) → Piper o edge-tts (TTS)
  └─ devuelve WAV + cabeceras de texto
```

### Hitos de la fase A

| # | Hito | Criterio de aceptación |
|---|---|---|
| A0 | Loopback I²S | Grabar 3 s y oírlo |
| A1 | Grabar WAV en RAM | 5 s a 16 kHz sin cortes |
| A2 | POST al PC | El PC recibe el WAV y lo devuelve igual |
| A3 | STT | Llega `X-Transcript` con tu frase |
| A4 | LLM | Llega `X-Reply` con una respuesta coherente |
| A5 | TTS | Se escucha la respuesta |
| A6 | Push‑to‑talk | Botón BOOT: mantener, hablar, soltar, escuchar |
| A7 | Robustez | Timeout, reintento y mensaje de error |

---

## 5. Formatos y ancho de banda

| Formato | Tasa | Comentario |
|---|---|---|
| PCM16 24 kHz | 48 KB/s | Calidad por defecto |
| PCM16 16 kHz | 32 KB/s | Válido si el modelo lo acepta |
| G.711 μ-law 8 kHz | 8 KB/s | **Plan de ahorro**: 1 byte/muestra |

Sin PSRAM, G.711 a 8 kHz reduce 6× el tráfico y la memoria. Se valida en el hito M1.

## 6. Presupuesto de memoria (sin PSRAM)

| Consumo | Estimado |
|---|---|
| TLS (mbedTLS) | 30–40 KB |
| Cliente WebSocket | 4–8 KB |
| Cola de reproducción (0,5 s) | 24 KB (PCM16 24 k) |
| DMA I²S | 4–8 KB |
| Parseo JSON | 4–8 KB |
| **Total** | **~70–90 KB** de los ~250 KB libres |

Viable, pero hay que medir en cada hito. Si no cabe: bajar a G.711 o cambiar el módulo (PSRAM).

## 7. Stack e IDE

**Decisión: ESP‑IDF 5.5 como herramienta principal**, con Arduino solo para prácticas triviales.

| Ámbito | Herramienta | Por qué |
|---|---|---|
| Audio, códec, red, IA | **ESP‑IDF 5.5 + VS Code** | Drivers oficiales, componentes y depuración |
| Prácticas de GPIO/I²C | Arduino IDE (opcional) | Más rápido para un blink |
| Servidor del chatbot | Python en el PC | Whisper + DeepSeek + Piper |

### Qué ahorra ESP‑IDF en este proyecto

| Necesidad | En Arduino | En ESP‑IDF |
|---|---|---|
| Códec ES8311/ES7210 | librerías de terceros | `esp_codec_dev` (oficial) |
| I²S | API limitada | `driver/i2s_std` con DMA |
| HTTP / WebSocket | librerías externas | `esp_http_client`, `esp_websocket_client` |
| TLS | BearSSL / WiFiClientSecure | mbedTLS |
| Wake word y AEC | no disponible | ESP‑SR |
| Depuración | monitor serie | logs, JTAG, `idf.py monitor` |

### Coste de adoptarlo

- Instalación: ~2–3 GB (instalador oficial o extensión de VS Code).
- Curva: CMake + `menuconfig` (un día).
- Los sketches triviales tardan un poco más que en Arduino.

### Instalación (Windows)

1. Instalar **ESP‑IDF 5.5** (instalador oficial o extensión **ESP‑IDF** de VS Code).
2. `idf.py set-target esp32s3`
3. `idf.py build flash monitor`

> El firmware original del kit ya es ESP‑IDF 5.5.3: mismos drivers y misma configuración de placa.
> Con esto, el cliente del chatbot (grabar, enviar, reproducir) se escribe con APIs oficiales y
> el código de audio deja de depender de librerías de terceros.

## 8. Hitos de la fase B (realtime)

> Los hitos de la fase A (la que se hace primero) están en la sección 4 bis.

| # | Hito | Criterio de aceptación |
|---|---|---|
| M0 | **Loopback I²S** | Grabar 3 s del micrófono y oírlo por el altavoz |
| M1 | **Conectar WSS** | Recibir `session.created` en el log |
| M2 | **Turno de texto** | Enviar texto y recibir `response.output_text.delta` |
| M3 | **Audio de entrada** | El log muestra la transcripción del micrófono |
| M4 | **Audio de salida** | Se escucha la respuesta por el altavoz |
| M5 | **Full duplex + barge-in** | Hablar mientras responde lo interrumpe |
| M6 | **Palabra de activación** (opcional) | "Hey ESP" inicia la sesión |
| M7 | **Robustez** | 10 min sin cortes; reconexión automática |

## 9. Pruebas y métricas

| Métrica | Cómo se mide | Objetivo |
|---|---|---|
| Latencia al primer audio | `speech_stopped` → primer `output_audio.delta` | < 1,5 s |
| Duración del turno | timestamps del log | — |
| Chunks perdidos | contador en el cliente | < 0,1 % |
| Estabilidad | 10 min de conversación | 0 reinicios |

Matriz de prueba: español neutro · ruido de fondo · frases largas · interrupciones · 2 voces.

## 10. Riesgos y mitigaciones

| Riesgo | Mitigación |
|---|---|
| Eco (se oye a sí mismo) | Auricular, o AEC de ESP‑SR en M5 |
| Clave API en el dispositivo | Clave efímera desde un servidor propio, o NVS; **nunca** en el repo |
| Coste por minuto | Presupuesto y límite de sesión; medir consumo |
| Wi‑Fi 2,4 GHz congestionado | Medir RSSI; canal fijo en el router |
| Cambios de API | Fijar modelo y versión; registrar fecha de la prueba |

## 11. Estado y requisitos para la próxima sesión (fase A)

**Hecho:**

- [x] ESP‑IDF **v5.5.3** instalado y verificado (`idf.py --version`).
- [x] **PSRAM verificada**: 8 MB, 0 errores a 40 y 80 MHz (verificado).

**Pendiente:**

- [ ] Conectar el módulo de audio y el altavoz; comprobar I²C (`0x18`, `0x41`).
- [ ] Cable de **datos** en el puerto izquierdo (COM7).
- [ ] Cuenta DeepSeek con saldo mínimo (~1 USD) **o** Ollama local (coste 0).
- [ ] Python: `pip install fastapi uvicorn faster-whisper edge-tts` (o Piper).

**Audio (en pausa):** el módulo no respondió por I²C; se retoma cuando se resuelva el hardware.

---

## Inventario del kit

| Elemento | Detalle | Estado |
|---|---|---|
| Módulo ESP32-S3 | N16R8 · 16 MB flash · PSRAM 8 MB (verificada) · 2 USB‑C | ✅ |
| Shield LAFVIN AI Chatbot | Headers para módulo, pantalla, códec y botones UP/DOWN | ✅ |
| Pantalla TFT 2.0" | 320×240 SPI (ST7789), header de 8 pines | ✅ probada en `InfoDash` |
| Módulo de audio | ES8311 (DAC) + ES7210 (ADC) + altavoz | ✅ probado en `ChatBot_ESP` |
| Cámara | Módulo DVP con flex | ✅ OV2640, PID `0x26` |
| Botones | 2 en la shield (UP/DOWN) + 4 táctiles sueltos | ✅ |
| Protoboard | 4 tableros | ✅ |
| Cableado | Dupont macho‑macho, macho‑hembra, puentes | ✅ |

> **Pinout completo:** [`pinout.md`](pinout.md).

---

## Fase 1 — Placa sola

Sin periféricos. Sirve para dominar GPIO, buses y persistencia.

| # | Proyecto | Qué aprendes | Dificultad | Tiempo |
|---|---|---|---|---|
| 02 | `02_buttons` — botones y antirrebote | GPIO, interrupciones, `millis()` | ★ | 1 h |
| 03 | `03_i2c_scan` — escáner I²C | Bus I²C, direcciones de dispositivos | ★ | 1 h |
| 04 | `04_adc` — lectura analógica | ADC, media móvil, calibración | ★★ | 2 h |
| 05 | `05_nvs` — configuración persistente | NVS/Preferences, guardar ajustes | ★★ | 2 h |

> En el repositorio: `pruebas_perifericos/ScanPairs` escanea el bus I²C **buscando los pines**; `Diagnostic_esp32`
> cubre el escaneo de direcciones con pines fijos (1/2).

---

## Fase 2 — Pantalla

| # | Proyecto | Qué aprendes | Dificultad | Tiempo |
|---|---|---|---|---|
| 06 | `06_display_test` — encender el TFT | SPI, ST7789, colores y texto | ★★ | 2 h |
| 07 | `07_status_panel` — estado en pantalla | Unir 01 + 06: el panel local | ★★ | 2 h |
| 08 | `08_menu` — menú con botones | Máquina de estados, UI | ★★★ | 4 h |

**Pines:** SCLK 41 · MOSI 40 · CS 47 · DC 39 · RST 4 · BLK 42.

---

## Fase 3 — Audio

| # | Proyecto | Qué aprendes | Dificultad | Tiempo |
|---|---|---|---|---|
| 09 | `09_tone` — tono y WAV por I²S | I²S, códec ES8311, PA_EN | ★★★ | 3 h |
| 10 | `10_microphone` — captura de audio | ES7210, nivel y forma de onda | ★★★ | 4 h |
| 11 | `11_sound_meter` — vúmetro | FFT, filtros | ★★★★ | 5 h |

**Pines:** MCLK 38 · BCLK 14 · WS 13 · DIN 12 · DOUT 45 · PA_EN 48 · I²C SDA 1 / SCL 2.
**Direcciones:** ES8311 `0x18` · ES7210 `0x41` (7 bits).

---

## Fase 4 — Cámara

| # | Proyecto | Qué aprendes | Dificultad | Tiempo |
|---|---|---|---|---|
| 12 | `12_camera_capture` — foto JPEG | DVP, `esp_camera` | ★★★ | 3 h |
| 13 | `13_webcam` — cámara por Wi‑Fi | Streaming HTTP (une 01 + 12) | ★★★ | 4 h |
| 14 | `14_motion` — timelapse y movimiento | Comparación de imágenes | ★★★★ | 6 h |

> En el repositorio: `Camara_WebServer` cubre 12 + 13 en Arduino; `web_camara` es la versión
> ESP‑IDF mantenida (MJPEG, foto y estado).

**Pines (verificados en esta unidad, estándar ESP32‑S3‑EYE):** XCLK 15 · PCLK 13 · VSYNC 6 · HREF 7 ·
D0–D7 11/9/8/10/12/18/17/16 · SIOD 4 · SIOC 5.

> ⚠️ El pin **SIOD de la cámara (GPIO4)** coincide con el **RST de la pantalla**. No uses cámara y
> pantalla a la vez sin resolver ese conflicto.

---

## Fase 5 — Integración

| # | Proyecto | Qué aprendes | Dificultad | Tiempo |
|---|---|---|---|---|
| 15 | `15_sensor_station` — estación con pantalla y web | Integrar todo | ★★★ | 6 h |
| 16 | `16_mqtt_gateway` — gateway MQTT + dashboard | MQTT, broker, tiempo real | ★★★★ | 8 h |
| 17 | `17_voice_bot` — chatbot de voz | STT/TTS + API (OpenAI/DeepSeek) | ★★★★★ | 12 h |
| 18 | `18_robot` — robot móvil | Motores, driver, control | ★★★★★ | 15 h |

---

## Ruta recomendada (primeras 8 semanas)

| Semana | Proyecto | Resultado |
|---|---|---|
| 1 | 02 botones | Dominas GPIO e interrupciones |
| 2 | 03 I²C + 06 display | Ves el bus y la pantalla funcionando |
| 3 | 07 panel de estado | Tu primer HMI local |
| 4 | 04 ADC + 05 NVS | Sensores y configuración guardada |
| 5 | 09 tono + 10 micrófono | Audio de salida y entrada |
| 6 | 12 cámara + 13 webcam | Visión por Wi‑Fi |
| 7 | 15 estación | Todo integrado |
| 8 | 16 MQTT | Caso de negocio completo |

---

## Relación con los casos de uso

| Caso de uso | Proyectos que lo construyen |
|---|---|
| Cadena de frío | 01 + 04 (sensor) + 16 (MQTT) + 07 (panel) |
| OEE en manufactura | 01 + 02 (contador) + 16 |
| Mantenimiento predictivo | 01 + 04 (vibración) + 16 |
| Eficiencia energética | 01 + 04 (corriente) + 16 |
| Inspección visual | 12 + 13 |

---

## Compras para desbloquear lo que falta

| Elemento | Para qué | Coste aproximado |
|---|---|---|
| SHT31 o DHT22 | Temperatura/humedad (cadena de frío) | 5 USD |
| DS18B20 | Temperatura sumergible | 3 USD |
| HC‑SR04 | Distancia (nivel, presencia) | 3 USD |
| PIR HC‑SR501 | Detección de movimiento | 2 USD |
| ADXL345 | Vibración (mantenimiento) | 5 USD |
| SCT‑013 + burden | Corriente (energía) | 8 USD |
| Módulo relé 5 V | Actuar sobre cargas | 3 USD |
| Driver TB6612 + 2 motores + chasis | Robot | 25 USD |

> Nada de esto es necesario para las fases 1 y 2: se empieza con lo que ya hay.
