# 04 · Solución de problemas

Fallos **realmente encontrados** durante el montaje, con su causa y su arreglo.

---

## Durante la instalación

| Síntoma | Causa | Solución |
|---|---|---|
| `gen_esp32part.exe: error: can't open '.../partitions.csv'` | Esquema de particiones en **Custom** y el sketch no trae `partitions.csv` | Cambiar a `Huge APP`, o añadir el archivo a la carpeta |
| `Failed to connect to ESP32-S3: No serial data received` | El chip no entró en modo descarga, o el puerto es otro dispositivo | **BOOT + RST**, verificar el COM, bajar la velocidad a 115200 |
| El grabador no lista ningún puerto | Cable de solo carga, o navegador sin soporte | Otro cable; **Chrome/Edge** |
| El grabador lista varios COM y no sabes cuál | Puertos fantasma (Bluetooth, otros USB) | **Desconecta la placa, mira la lista, reconéctala: el COM nuevo es el tuyo** |
| Falla el `Connect` del grabador | El Monitor Serie del IDE tiene el puerto ocupado | Cerrar el monitor del IDE |

---

## Después de grabar

| Síntoma | Causa | Solución |
|---|---|---|
| El monitor serie sale vacío | La placa quedó en **modo descarga** (BOOT pisado) | Soltar BOOT, desconectar y reconectar sin tocarlo, pulsar RST |
| El monitor sale vacío (2) | `USB CDC On Boot` desactivado, o el puerto es el CH343 | `CDC On Boot: Enabled`; usar el USB nativo |
| No aparece la red `Xiaozhi.XXXX` | El sufijo no es literal; el móvil cachea la lista | Buscar **cualquier red nueva y abierta**; apagar/encender WiFi del móvil |
| Aparece la red pero no abre la página | Redirección automática bloqueada | Abrir `http://192.168.4.1` a mano |
| Conecta al WiFi pero no dicta el código | Credenciales mal, o red de 5 GHz | Reconfigurar; verificar que la red sea 2.4 GHz |
| No alcancé a oír el código | Dictado rápido en inglés | **Serial Monitor** → pulsar RST → leer `Verification code:` |
| La consola rechaza el código | Plazo vencido (lo fija el servidor con `timeout_ms`) | Pulsar RST para obtener uno nuevo |

---

## Durante el uso

| Síntoma | Causa | Solución |
|---|---|---|
| **No responde a "Hi ESP"** pero sí al botón | WakeNet no reconoce la pronunciación | Usar **BOOT**; o pronunciar *"jai esp"* despacio y cerca |
| Muestra `Online` pero no contesta | El dispositivo nunca despertó | El contador `Última conversación: Ninguno` lo confirma: activar con BOOT |
| Responde en inglés | Idioma del agente mal | Consola → Agente → Idioma: español |
| Respuestas larguísimas | Falta límite en el prompt | Añadir "máximo 2 frases o 30 palabras" |
| Lee "asterisco asterisco" | El modelo usa markdown | Añadir "nada de listas, asteriscos ni emojis" |
| Inventa datos | Sin regla de honestidad | Añadir "si no lo sabes, dilo" |
| Va lento en ciertas horas | Servicio gratuito compartido | Es lo esperado; probar en otro horario |
| Deja de responder de golpe | Servicio caído o internet caído | Probar otro dispositivo con internet; revisar el estado en la consola |

---

## Diagnóstico por el puerto serie

El monitor serie es la herramienta más útil. Con el grabador web:

```
Connect → puerto nativo → Serial Monitor → RST
```

Qué buscar:

| Línea | Significa |
|---|---|
| `wake word detected` | El detector funcionó |
| `connecting to server...` | Tiene WiFi, va al servidor |
| `Verification code: NNNNNN` | Código de vinculación |
| `Starting WiFi AP: ...` | No tiene credenciales válidas: modo configuración |
| Reinicio en bucle | Firmware o particiones mal: `Erase Flash` y regrabar |

---

## El error más caro: confundir "cerrar el editor" con "cambiar la placa"

Un sketch abierto o cerrado en el IDE **no cambia nada** en el dispositivo. La placa ejecuta
el **último firmware grabado**. Si sigue pitando o haciendo algo viejo, es porque ese
firmware sigue dentro; solo se cambia pulsando **Subir**.

---

## Cuándo regrabar desde cero

Si nada funciona:

1. Grabador web → **Connect**.
2. ✅ **Erase Flash**.
3. **Flash**.
4. Reconfigurar WiFi y volver a vincular (código nuevo).

Es 5 minutos y descarta cualquier estado corrupto.
