# Anexo B · Checklist de puesta en marcha

Lista para imprimir o copiar. Marca cada casilla en orden.

---

## Antes de empezar

- [ ] Placa ESP32-S3 N16R8 con el módulo de audio conectado
- [ ] Cable USB-C **de datos**
- [ ] Red WiFi **2.4 GHz con internet** y su contraseña
- [ ] Móvil a mano
- [ ] **Chrome o Edge** instalado
- [ ] Cuenta creada en [xiaozhi.me](https://xiaozhi.me)

> Referencias: [tutorial de LAFVIN](https://lafvin-ai-chatbot.readthedocs.io/en/latest/Tutorial/4.xiaozhi_ai.html)
> · [consola](https://xiaozhi.me/console) · [grabador](https://lafvintech.github.io/Lafvin_Web_Flasher/)

---

## Fase 1 · Verificar el hardware (15 min)

- [ ] Subir `AudioTest` → en el monitor aparecen `0x18` y `0x41`
- [ ] El ES8311 responde con ID `0xFD=0x83`
- [ ] Pulsar `t` → se oye el tono de 440 Hz
- [ ] Subir `MicTest` → el vúmetro reacciona al hablar
- [ ] En silencio marca entre −75 y −60 dB

> Si algo falla aquí, **detente**: el problema es de cableado o alimentación.

---

## Fase 2 · Cuenta y agente (5 min)

- [ ] Registro en xiaozhi.me (Google o teléfono)
- [ ] Agente creado (**Nativo**)
- [ ] Voz masculina en español seleccionada
- [ ] Idioma: español
- [ ] Rol pegado y guardado
- [ ] Modelo de lenguaje asignado

---

## Fase 3 · Flashear (10 min)

- [ ] Abrir el [grabador de LAFVIN](https://lafvintech.github.io/Lafvin_Web_Flasher/) en Chrome/Edge
- [ ] Device: `ESP32S3 AI Chatbot Kit`
- [ ] Firmware: `Xiaozhi-esp32` · Versión: `2.2.4`
- [ ] **Connect** → elegir el puerto correcto
- [ ] Aparece `ESP32-S3`
- [ ] ✅ **Erase Flash** marcado (primera vez)
- [ ] **Flash** → barra al 100 %
- [ ] **Disconnect**
- [ ] Pulsar **RST**

---

## Fase 4 · WiFi (5 min)

- [ ] En el móvil aparece una red nueva y abierta `Xiaozhi.XXXX`
- [ ] Conectado a ella
- [ ] Se abrió la página de configuración (o `http://192.168.4.1`)
- [ ] Red de **2.4 GHz** seleccionada
- [ ] Contraseña escrita y **Save**
- [ ] La placa se reinicia (o pulsar RST a los 30 s)

---

## Fase 5 · Vincular (5 min)

- [ ] La placa dicta un código de 6 dígitos
- [ ] (Alternativa) leído en `Serial Monitor` → `Verification code:`
- [ ] Si se pierde o vence: **RST** y sale uno nuevo
- [ ] Consola → Agente **Nativo** → **Add Device**
- [ ] Código introducido → **Confirm**
- [ ] Acuerdo de acceso: **Código abierto (gratuito)** → *Empieza a usar*
- [ ] El dispositivo aparece como **Online**

---

## Fase 6 · Primera conversación

- [ ] Pulsar **RST** y esperar 20 s
- [ ] **Pulsar BOOT** (o decir "Hi ESP")
- [ ] Hablar en español
- [ ] Recibe respuesta por el altavoz

---

## Fase 7 · Evaluar la calidad

- [ ] Pregunta simple → responde en 2 frases o menos
- [ ] Pregunta sin respuesta posible → **admite que no lo sabe**
- [ ] Hablar bajo/lejos → **pide repetir** en lugar de inventar
- [ ] Interrumpir mientras habla → se calla (o se comporta de forma aceptable)
- [ ] Anotar la **latencia** en segundos
- [ ] Anotar si el español suena natural

---

## Registro del montaje

| Dato | Valor |
|---|---|
| Fecha | 2026-11-20 |
| MAC de la placa | `30:30:F9:19:09:28` |
| Firmware | Xiaozhi-esp32 **2.2.4** |
| Nombre del AP | `Xiaozhi.0929` |
| Agente | Nativo |
| Puerto usado para grabar | nativo (COM7 en este PC) |
| Activación | **BOOT** (la palabra "Hi ESP" no disparó de forma fiable) |

---

## Notas

- Si la palabra "Hi ESP" no funciona, **no es un fallo del montaje**: el botón es una
  activación válida.
- Si algún día hay que regrabar, recordar que `Erase Flash` borra la vinculación y habrá que
  obtener un código nuevo.
