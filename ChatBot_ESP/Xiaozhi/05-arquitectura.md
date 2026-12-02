# 05 · Arquitectura y límites

Qué hace realmente el dispositivo, qué se queda en la nube, y qué alternativas hay.

---

## El reparto de trabajo

```
   ┌──────────────┐          ┌──────────────────┐
   │  ESP32-S3    │          │  Servidor        │
   │  (cliente)   │          │  Xiaozhi         │
   ├──────────────┤          ├──────────────────┤
   │ Captura I²S  │  audio   │ STT (transcribe) │
   │ Codifica     │─────────►│ LLM (responde)   │
   │ Reproduce    │◄─────────│ TTS (sintetiza)  │
   │ Wake word    │  voz     │ Rol, memoria     │
   └──────────────┘          └──────────────────┘
```

**En el chip:** captura de micrófono, reproducción de altavoz, compresión de audio, detección
de la palabra de activación, conexión WiFi y WebSocket.

**En la nube:** transcripción, el modelo de lenguaje, la voz sintética y el rol del agente.

Por eso el ESP32-S3 puede hacer esto con 8 MB de PSRAM: **no ejecuta ningún modelo grande**.

---

## Límites que conviene tener claros

| Límite | Consecuencia |
|---|---|
| Depende de internet | Sin red, no hay asistente |
| Depende de un servicio gratuito | Puede ir lento en horas punta, cambiar o desaparecer |
| Plan "solo aprendizaje" | No válido para uso comercial |
| Tu voz sale de casa | Se procesa en servidores de terceros |
| ~1–2 s de latencia | Aceptable, pero no es conversación instantánea |
| Wake word en inglés | "Hi ESP" fijo; solución: botón |

---

## Alternativas si quieres independencia

### A. Autoalojar el servidor de Xiaozhi

El firmware es MIT y existe un servidor comunitario
([xiaozhi-esp32-server](https://github.com/xinnan-tech/xiaozhi-esp32-server), también MIT).

- **Ganas:** control del STT/LLM/TTS, sin depender del servicio público, y puedes usar
  Whisper + DeepSeek + Piper en español.
- **Cuesta:** un PC o VPS encendido, Docker, y configurar los proveedores.
- **Latencia:** similar o mejor, si todo está en la red local.

### B. Pipeline propio en el PC

ESP32 graba → HTTP al PC → faster-whisper → LLM → Piper → WAV de vuelta.

- **Ganas:** control total, español excelente, coste casi cero, privacidad.
- **Cuesta:** escribir las dos mitades (cliente y servidor FastAPI).
- **Ventaja:** reutiliza lo que ya funciona en este repositorio (`AudioTest`, `MicTest`).

### C. Comandos offline con ESP-SR

WakeNet + MultiNet en el propio chip.

- **Ganas:** sin internet, sin PC, latencia mínima.
- **Cuesta:** solo comandos fijos, y **MultiNet no soporta español** (chino/inglés).

---

## Comparativa

| | Xiaozhi nube | Servidor propio | Pipeline propio | Comandos offline |
|---|---|---|---|---|
| Conversación natural | ✅ | ✅ | ✅ | ❌ |
| Español | ✅ | ✅ | ✅ | ❌ |
| Sin internet | ❌ | ✅ (LAN) | ✅ | ✅ |
| PC encendido | ❌ | ✅ | ✅ | ❌ |
| Control total | ❌ | ✅ | ✅ | ✅ |
| Esfuerzo | ✅ mínimo | medio | alto | medio |

---

## Qué se aprendió en este montaje (vale para cualquiera de las opciones)

1. **Verificar el hardware antes que el software.** Los sketches de audio probaron el códec,
   el I²C y el I²S sin depender de la nube. Cuando algo falla después, se descarta el hardware.
2. **El puerto serie es el mejor diagnóstico.** Casi todos los problemas se ven ahí.
3. **Compilar no es funcionar.** Un firmware compila perfectamente y no arranca si los pines
   configurados no son los del hardware real.
4. **Las etiquetas del módulo no siempre coinciden con el punto de vista del firmware.**
   En este caso coincidieron, pero conviene comprobarlo.

---

## Siguiente paso sugerido

Antes de invertir en una alternativa, usar Xiaozhi unos días y anotar:

- latencia percibida;
- si las respuestas son útiles o solo charla;
- cuántas veces falla la activación;
- si el español suena natural.

Con esos datos se decide con criterio en lugar de por entusiasmo.
