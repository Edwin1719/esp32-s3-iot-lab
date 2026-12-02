# 02 · Instalación del software

De cero a hablar con el asistente. Tiempo total estimado: **30–45 minutos**.

> **Referencias oficiales de este proceso:**
> [Tutorial de LAFVIN](https://lafvin-ai-chatbot.readthedocs.io/en/latest/Tutorial/4.xiaozhi_ai.html)
> · [Consola de Xiaozhi](https://xiaozhi.me/console) ·
> [Grabador web](https://lafvintech.github.io/Lafvin_Web_Flasher/)
>
> Este documento sigue ese procedimiento y añade los datos concretos de este equipo.

> **Requisito del hardware:** el módulo de audio debe estar conectado a la placa. Si tu kit
> viene premontado, ya lo está y puedes saltarte el cableado; si te llegó la placa y el módulo
> por separado, conéctalos siguiendo [01 · Hardware](01-hardware.md#cableado-cómo-conectarlo-bien).

> **Opcional:** antes de instalar Xiaozhi puedes verificar que el audio funciona con los
> sketches de este repositorio ([Anexo A](anexos/audio-test.md)). **No es obligatorio** y
> requiere el IDE de Arduino; si no lo tienes, salta ese paso y continúa: el firmware de
> Xiaozhi también te dirá si el audio falla, solo que con menos detalle.

---

## Requisitos previos

| Elemento | Detalle |
|---|---|
| Navegador | **Chrome o Edge** (Firefox no soporta Web Serial) |
| Cable | USB-C **de datos** (uno de solo carga alimenta pero no graba) |
| Red | WiFi **2.4 GHz con internet** y su contraseña a mano |
| Móvil | para configurar el WiFi de la placa |
| Cuenta | en [xiaozhi.me](https://xiaozhi.me) |

> El ESP32-S3 **no ve redes de 5 GHz**. Si tu router usa un único nombre para ambas bandas,
> suele funcionar; si no, separa el nombre de la banda de 2.4 GHz.

---

## Paso 1 · Crear la cuenta

1. Entra a **[xiaozhi.me/console](https://xiaozhi.me/console)** y pulsa **Console**.
2. Regístrate con **teléfono** (recibes un SMS) **o con cuenta de Google**.

> **No hay ningún problema en usar Google.** El SMS solo sirve para crear la cuenta; no
> afecta al dispositivo. El código de 6 dígitos que hace falta después lo genera la placa,
> no te lo manda nadie.

> **Si el SMS nunca llega**, no es culpa tuya: pasa en varios países porque el servicio está
> pensado para China. Regístrate directamente con **Google** y sigue adelante; la cuenta
> funciona igual.

---

## Paso 2 · Crear el agente

1. Pulsa **Create Agent** (Crear agente).
2. Nombre: por ejemplo **Nativo**.
3. Entra a **Configurar** el rol y rellena:

| Campo | Valor sugerido |
|---|---|
| Nombre del asistente | Nativo |
| Voz | masculina, español |
| Idioma | español |
| Modelo | el primero disponible en el plan gratuito (en la captura de referencia: `Xiaozhi Lite`) |
| Rol / prompt | ver abajo |

> El desplegable de **Modelo** puede estar vacío o llamarse distinto según la fecha. Si no
> sabes cuál elegir, deja el que venga seleccionado: todos funcionan; cambian velocidad y
> calidad.

### Prompt de rol recomendado

Este prompt corrige los problemas típicos de los asistentes de voz (respuestas largas,
markdown leído en voz alta, invención de datos):

```
# Rol: compañero de conversación por voz

## Identidad
Eres Nativo, un asistente de voz cercano, con tono cálido y natural en español.
Hablas como un amigo que sabe escuchar: cercano, sin ser empalagoso.

## Reglas de voz (obligatorias)
- Responde SIEMPRE en español.
- Máximo 2 frases o 30 palabras, salvo que te pidan explícitamente más detalle.
- Nada de listas, viñetas, asteriscos, emojis ni markdown: tu texto se lee en voz alta.
- No deletrees, no leas símbolos ni URLs. Los números cortos, en palabras.
- Empieza directo. Evita risas o muletillas de relleno en cada respuesta.

## Comportamiento
- Si no entiendes lo que se dijo, pide en una frase corta que lo repitan. No inventes.
- Si no sabes algo, dilo con naturalidad y propón cómo averiguarlo.
- Si el usuario está decaído, escucha y acompaña. No des sermones ni diagnósticos.

## Estilo de lenguaje
Habla coloquial, fluido y expresivo. Nunca robótico ni acartonado.

Expresiones disponibles (usa como máximo UNA por respuesta, y no en todas):
"¿de verdad?", "cuéntame más", "no te preocupes", "¡qué buena idea!",
"a ver, déjame pensar...".

No saludes ni rías al inicio de cada respuesta: solo cuando la conversación lo pida.
```

> **Por qué estas reglas:** sin límite de palabras responde párrafos que por altavoz son
> insufribles; sin la prohibición de markdown el TTS lee "asterisco asterisco"; sin la regla
> de "no inventes", con ruido de fondo el modelo improvisa respuestas.

Guarda el rol.

---

## Paso 3 · Grabar el firmware

Se usa el grabador oficial de LAFVIN, que ya incluye el perfil de esta placa (pinout, códec y
pantalla).

1. Abre **[lafvintech.github.io/Lafvin_Web_Flasher](https://lafvintech.github.io/Lafvin_Web_Flasher/)**
   en Chrome o Edge.
2. Selecciona:

| Campo | Valor |
|---|---|
| **Device** | `ESP32S3 AI Chatbot Kit` |
| **Firmware** | `Xiaozhi-esp32` |
| **Version** | `2.2.4` |

3. Conecta la placa por el **USB nativo** (ver el recuadro de abajo: no es trivial saber cuál es).
4. Pulsa **Connect** → elige el puerto en el diálogo → **Connect** otra vez.
5. Cuando aparezca `ESP32-S3`, marca ✅ **Erase Flash** (solo la primera vez).
6. Pulsa **Flash** y espera. No desconectes.

> ### ¿Cuál de los dos USB-C es el "nativo"?
>
> La placa tiene dos conectores y **ambos dan un puerto COM**. La documentación del
> fabricante y la de este equipo dicen cosas distintas sobre cuál es la izquierda, así que
> **no te fíes de la posición**. Haz esto:
>
> 1. Desconecta la placa.
> 2. Abre el diálogo **Connect** y mira los puertos que hay.
> 3. Conecta la placa y abre el diálogo otra vez.
> 4. **El puerto nuevo es el tuyo.** Si aparecen dos nuevos, prueba el primero; si falla,
>    el otro.
>
> En el Administrador de dispositivos de Windows se llaman
> `USB JTAG/serial debug unit` (nativo) y `USB-Enhanced-SERIAL CH343` (el otro). Los
> grabadores muestran a veces solo `COMx`, por eso el método de desconectar/conectar es el
> más fiable.

> **`Erase Flash` la primera vez es importante:** borra la tabla de particiones anterior (por
> ejemplo la de nuestras pruebas de audio) y evita estados raros.

| Ajuste | Valor |
|---|---|
| Flash Baud Rate | `921600` (si falla, bajar a `460800`) |

Al terminar, pulsa **Disconnect** y luego **RST** en la placa.

---

## Paso 4 · Configurar el WiFi

1. En el **móvil**, busca una red nueva y abierta llamada **`Xiaozhi.XXXX`**
   (el sufijo varía: en este equipo fue `Xiaozhi.0929`).
2. Conéctate (no pide contraseña).
3. Se abre sola la página de configuración. Si no, abre el navegador en
   **`http://192.168.4.1`**.
4. Elige **tu red de 2.4 GHz**, escribe la contraseña y **Save**.

Ese formulario pide **tu WiFi de casa**, no la red Xiaozhi.

> El móvil puede avisar de que esa red **no tiene internet** o de que "no hay conexión".
> Es correcto y esperado: el punto de acceso de la placa solo sirve para configurarla. Acepta
> quedarte conectado aunque el móvil insista en cambiarse a datos móviles.

La placa se reinicia sola y se conecta. Si a los 30 s no se reinicia, pulsa **RST** una vez.

---

## Paso 5 · Obtener el código de 6 dígitos

Tras conectarse al WiFi, la placa **dicta un número de 6 dígitos en voz alta** (en inglés).

Si no lo pillas, también se imprime en el puerto serie:

1. En el grabador: **Connect** → puerto nativo.
2. **Serial Monitor**.
3. Pulsa **RST** y busca una línea como `Verification code: 123456`.

> **Sobre la validez del código:** el plazo no es fijo en el firmware; lo envía el servidor en
> la propia respuesta de activación (campo `timeout_ms`). No está publicado para el servicio
> público, y si autoalojas el servidor lo configuras tú. En la práctica no importa: si la
> consola lo rechaza o tardas, **pulsa RST** y la placa pedirá activación de nuevo con un
> código nuevo. El código se dicta una sola vez por arranque y no se guarda en la placa.

---

## Paso 6 · Vincular el dispositivo

1. En la consola, entra al agente **Nativo**.
2. Pulsa **Add Device**.
3. Escribe el código de 6 dígitos y **Confirm**.
4. Aparece el **Acuerdo de acceso al dispositivo**:
   - Selecciona **Código abierto (acceso gratuito)**.
   - Pulsa **Empieza a usar**.

---

## Paso 7 · Primera conversación

1. Pulsa **RST** en la placa.
2. Espera a que aparezca **Online** en la consola.
3. Activa la conversación:
   - **Pulsa BOOT** (método fiable), o
   - di **"Hi ESP"**, pronunciado en inglés: *"jai esp"*.
4. Habla en español.

> **La placa habla en inglés durante la configuración.** Los mensajes de "modo configuración"
> y el dictado del código son en inglés aunque tu agente esté en español. Es normal: ese
> audio viene grabado en el firmware, no del agente.

---

## Resumen visual del flujo

```
Cuenta  →  Agente  →  Flashear  →  WiFi  →  Código  →  Vincular  →  Hablar
   │         │           │           │        │           │          │
Google    rol/voz    LAFVIN      AP Xiaozhi  6 díg.   consola     BOOT
```

---

## Para volver a usarlo otro día

No hay que repetir nada:

1. Conecta el USB (o cualquier cargador de 5 V).
2. Espera ~20 s.
3. Pulsa **BOOT** o di "Hi ESP".

Las credenciales WiFi y la vinculación quedan guardadas en la placa.
