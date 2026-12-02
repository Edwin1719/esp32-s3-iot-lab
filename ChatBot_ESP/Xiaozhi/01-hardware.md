# 01 · Hardware

Todo lo que hay que saber del equipo físico, con los datos **medidos en laboratorio**, no
copiados del folleto.

---

## Componentes

| Elemento | Detalle | Verificado |
|---|---|---|
| Placa | ESP32-S3 (QFN56) rev **v0.2**, 2 núcleos, 240 MHz | ✅ |
| Flash | **16 MB** @ 80 MHz | ✅ |
| PSRAM | **8 MB** (AP_3v3), lectura/escritura OK | ✅ |
| MAC de fábrica | `30:30:F9:19:09:28` | ✅ |
| Módulo de audio | LAFVIN Audio Codec Module | ✅ |
| Códec de salida | **ES8311** (DAC) en I²C `0x18` | ✅ |
| Códec de entrada | **ES7210** (ADC, 2 micrófonos) en I²C `0x41` | ✅ |
| Altavoz | ovalado, conectado a la placa del módulo | ✅ |
| Pantalla | TFT ST7789 320×240 (no usada por este firmware) | ⚠️ |
| Cámara | OV2640 (pinout S3-EYE, no usada aquí) | ⚠️ |
| Alimentación | 5 V / 2 A recomendados | — |

Firma del ES8311 leída por I²C: **`0xFD = 0x83`, `0xFE = 0x11`**. Si esos dos valores salen
distintos, el chip no es el esperado.

---

## Pinout del audio (verificado)

| Pin del módulo | GPIO ESP32-S3 | Función |
|---|---|---|
| **SDA** | 1 | bus I²C |
| **SCL** | 2 | bus I²C |
| **MCLK** | 38 | reloj maestro (4,096 MHz a 16 kHz) |
| **BCLK** | 14 | reloj de bits |
| **WS** | 13 | word select / LRCK |
| **DIN** | 12 | dato **desde** el códec (micrófono) |
| **DOUT** | 45 | dato **hacia** el códec (altavoz) |
| **PA_EN** | 48 | habilita el amplificador |
| **GND** | GND | masa común |
| **5V** | 5V | alimentación del módulo |

> Esta tabla coincide **13 de 13** con el perfil `CAMERA_MODEL_ESP32S3_EYE` del driver de
> cámara y con la documentación oficial de LAFVIN. El cableado es correcto y no necesita
> inversiones.

### Notas de los pines delicados

- **GPIO45** es un *strapping pin* (selecciona la tensión de VDD_SPI). Funciona, pero si algún
  día la placa no arranca con el módulo conectado, es el primer sospechoso.
- **PA_EN (48)** está tirado a alto por hardware en esta revisión: el amplificador queda
  habilitado aunque no se controle. Por eso se oye un siseo leve con el módulo alimentado.
- **GPIO4** es SIOD de la cámara **y** RST de la pantalla. No uses cámara y pantalla a la vez.

---

## Otros periféricos (para referencia)

### Pantalla ST7789 (SPI)

| Señal | GPIO |
|---|---|
| SCLK | 41 |
| MOSI | 40 |
| CS | 47 |
| DC | 39 |
| RST | 4 |
| BLK | 42 |

### Botones

| Botón | GPIO | Estado |
|---|---|---|
| BOOT | 0 | ✅ usado para activar la conversación |
| UP | 20 | ⚠️ sin verificar |
| DOWN | 19 | ⚠️ sin verificar |

### Cámara OV2640 (opcional, no usada aquí)

XCLK 15 · PCLK 13 · VSYNC 6 · HREF 7 · SIOD 4 · SIOC 5 · D0–D7: 11, 9, 8, 10, 12, 18, 17, 16

---

## Puertos USB

| Conector | Controlador | Aparece como | Uso |
|---|---|---|---|
| **Nativo** | USB-Serial/JTAG del chip | `USB JTAG/serial debug unit` | **Grabar y ver el monitor** |
| CH343 | CH343 (UART0) | `USB-Enhanced-SERIAL CH343` | Consola UART alternativa |

En este proyecto se grabó siempre por el **nativo**. El número de COM cambia según el PC y el
orden de conexión (en este equipo fue COM7), así que **confirma siempre el puerto en el IDE o
en el grabador** antes de usarlo.

---

## Cableado: cómo conectarlo bien

> **¿Tu kit viene premontado?** Si el módulo de audio ya está enchufado a la placa (o la
> placa va sobre una shield con el módulo soldado), **no tienes que cablear nada**: salta esta
> sección. Solo aplica si te llegaron la placa y el módulo por separado, con cables Dupont.

### Esquema de conexión

```
     MÓDULO DE AUDIO                        ESP32-S3
   ┌────────────────┐                    ┌──────────────┐
   │  5V    ●───────┼────────────────────┤ ● 5V         │
   │  GND   ●───────┼────────────────────┤ ● GND        │
   │  SDA   ●───────┼────────────────────┤ ● GPIO1      │
   │  SCL   ●───────┼────────────────────┤ ● GPIO2      │
   │  MCLK  ●───────┼────────────────────┤ ● GPIO38     │
   │  BCLK  ●───────┼────────────────────┤ ● GPIO14     │
   │  WS    ●───────┼────────────────────┤ ● GPIO13     │
   │  DIN   ●───────┼────────────────────┤ ● GPIO12     │  ← audio del micrófono
   │  DOUT  ●───────┼────────────────────┤ ● GPIO45     │  ← audio al altavoz
   │  PA_EN ●───────┼────────────────────┤ ● GPIO48     │
   └────────────────┘                    └──────────────┘
```

### Orden recomendado

1. **Desconecta la placa del USB** antes de tocar cables.
2. Conecta primero **GND** y **5V**.
3. Después **SDA (1)** y **SCL (2)**.
4. Por último los cinco de audio: MCLK 38, BCLK 14, WS 13, DIN 12, DOUT 45.

**Nunca conectes ni desconectes cables con la placa alimentada.** Un error con 5 V en el pin
equivocado destruye el códec.

### Convención de colores recomendada

| Color | Uso |
|---|---|
| Rojo | 5 V |
| Negro | GND |
| Azul | I²C (SDA/SCL) |
| Amarillo / naranja | relojes (MCLK, BCLK, WS) |
| Verde | datos (DIN, DOUT) |
| Blanco | PA_EN |

---

## Verificación rápida del hardware

Antes de instalar Xiaozhi conviene comprobar que el audio funciona. Se hace con los sketches
de este repositorio, sin depender de la nube:

- [`../../pruebas_perifericos/AudioTest`](../../pruebas_perifericos/AudioTest/) — escanea I²C, inicializa el ES8311 y reproduce un tono.
- [`../../pruebas_perifericos/MicTest`](../../pruebas_perifericos/MicTest/) — inicializa el ES7210 y dibuja un vúmetro.

Detalle en [Anexo A](anexos/audio-test.md).

### Resultados medidos en este equipo

| Métrica | Valor |
|---|---|
| I²C | `0x18` y `0x41` responden |
| Tono de salida | 440 Hz audible, fuerte y claro |
| Ruido de fondo del micrófono | −59 a −61 dBFS en silencio |
| Respuesta a palmada | sube de forma clara |
