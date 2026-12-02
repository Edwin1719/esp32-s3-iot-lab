# 03 · Operación

Cómo se usa el asistente una vez instalado, y qué se puede cambiar.

---

## Uso diario

1. Conecta el USB o un cargador de **5 V**.
2. Espera **10–20 segundos** (se conecta al WiFi y al servidor).
3. Activa la conversación:
   - **Pulsa BOOT** ← el método fiable en este equipo, o
   - di **"Hi ESP"** (pronunciado *"jai esp"*, en inglés).
4. Habla en español.
5. Para cortar, pulsa **BOOT** otra vez.

---

## Qué necesita estar encendido

| Elemento | ¿Necesario? |
|---|---|
| Placa alimentada | ✅ Sí |
| WiFi 2.4 GHz **con internet** | ✅ Sí |
| Servidores de Xiaozhi | ✅ Sí (no depende de ti) |
| El agente "Nativo" en la cuenta | ✅ Sí (no lo borres) |
| PC encendido | ❌ No |
| Navegador / consola abierta | ❌ No |
| Cable de datos | ❌ No basta un cargador |

> La [consola de Xiaozhi](https://xiaozhi.me/console) es solo el **panel de configuración**.
> No hace falta tenerla abierta: la configuración vive en el servidor, no en tu navegador.

---

## Qué se puede cambiar y dónde

| Cambio | Dónde | ¿Requiere reflashear? |
|---|---|---|
| Rol / personalidad | Consola → Agente → Configurar | ❌ No |
| Voz (masculina/femenina) | Consola → Agente → Configurar | ❌ No |
| Idioma de conversación | Consola → Agente → Configurar | ❌ No |
| Modelo de lenguaje | Consola → Agente → Configurar | ❌ No |
| Palabra de activación | **Firmware** | ✅ Sí (ver abajo) |
| Red WiFi | AP de configuración | ❌ No |
| Firmware | Grabador web | — |

---

## La palabra de activación

**"Hi ESP" está fijada en el firmware.** No es un ajuste de la nube: es un modelo de
reconocimiento (WakeNet) entrenado para esa frase y compilado dentro del binario.

### Por qué no se puede poner "Hola, Nativo"

WakeNet no transcribe: compara el audio contra un patrón acústico concreto. Cada palabra es
un modelo entrenado. Espressif publica un conjunto cerrado (predominantemente en inglés) y,
para palabras nuevas, ofrece un **proceso de personalización** pensado para empresas.

### Opciones reales

| Opción | Coste | Viabilidad |
|---|---|---|
| **Usar el botón BOOT** | 0 | ✅ inmediata, ya funciona |
| Elegir otra palabra preentrenada | 0 | Requiere recompilar con ESP-IDF |
| Personalización con Espressif | De pago | Proceso comercial, semanas |
| Motor alternativo (p. ej. Porcupine) | Licencia | Proyecto aparte |

**Recomendación:** usar el botón. Es más cómodo que una palabra en inglés mal pronunciada, y
la palabra en español tiene sentido cuando se construya un asistente propio.

---

## Volver a configurar el WiFi

Solo hace falta si cambiaste la contraseña del router o de red:

1. Al arrancar sin WiFi válido, la placa crea el AP **`Xiaozhi.XXXX`**.
2. Conéctate desde el móvil.
3. Abre `http://192.168.4.1` y configura la nueva red.

---

## Cambiar el dispositivo de agente

Si creas otro agente y quieres mover el dispositivo:

1. En la consola, entra al agente nuevo.
2. **Add Device** → necesitas un **código nuevo**: pulsa **RST** y escúchalo.
3. Si el código viejo no se acepta, es porque venció su plazo (lo fija el servidor) o porque
   ya se usó: pulsa **RST** para obtener uno nuevo.

---

## Cuidados

- **No grabes otro firmware** en esta placa si quieres conservar Xiaozhi: al cambiar la tabla
  de particiones es probable que tengas que volver a vincular.
- **No borres el agente** en la consola: el dispositivo se queda sin a quién preguntar.
- **No mantengas BOOT pulsado al encender**: entra en modo descarga y no arranca.
