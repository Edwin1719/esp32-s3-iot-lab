# Anexo A · Verificar el audio antes de instalar Xiaozhi

Estas pruebas no dependen de internet ni de Xiaozhi: sirven para saber si el **hardware**
está sano. Si aquí no hay sonido o el micrófono no capta, instalar el chatbot no arreglará
nada.

Los sketches están en este mismo repositorio:

- [`../../../pruebas_perifericos/AudioTest`](../../../pruebas_perifericos/AudioTest/) — salida (ES8311)
- [`../../../pruebas_perifericos/MicTest`](../../../pruebas_perifericos/MicTest/) — entrada (ES7210)

---

## Prueba 1 · Salida de audio

Sketch: **AudioTest**. Arranca en silencio y solo suena cuando se lo pides.

### Qué debe salir

```
==================================================
 AudioTest - modulo LAFVIN (ES8311 + ES7210)
==================================================

[1] Escaneo del bus I2C (SDA=1, SCL=2)
  Direccion | Estado
  ----------|-----------------------------
    0x18   | responde  <- ES8311 (DAC / altavoz)
    0x41   | responde  <- ES7210 (ADC / microfonos)
  2 dispositivo(s) en el bus.

[2] Inicializando ES8311
    I2S OK: MCLK=38 BCLK=14 WS=13 DOUT=45 @ 16000 Hz
    ES8311 configurado. ID 0xFD=0x83 0xFE=0x11

[3] En SILENCIO. Nada suena hasta que lo pidas.
```

### Comandos

| Tecla | Efecto |
|---|---|
| `t` | 3 segundos de tono 440 Hz |
| `l` | tono continuo (hasta `s`) |
| `s` | silencio |
| `m` | silenciar el chip |
| `u` | desilenciar |
| `+` / `-` | volumen |

### Interpretación

| Resultado | Significado |
|---|---|
| `0x18` + `0x41` | el módulo está alimentado y el I²C funciona |
| `ID 0xFD=0x83 0xFE=0x11` | es un ES8311 auténtico |
| Tono audible | DAC, amplificador y altavoz correctos |
| Sin sonido pero con siseo | el amplificador vive, no llegan datos: revisar I²S |

> Anota el **final de línea** del monitor: debe ser `Nueva línea` o `NL y CR`, o las teclas
> no llegan.

---

## Prueba 2 · Entrada de audio

Sketch: **MicTest**. Inicializa el ES7210 y dibuja un vúmetro.

### Qué debe salir

```
  ES7210 responde en 0x41.
  ES7210 configurado. REG43=0x1A REG44=0x1A REG11=0x60
  I2S RX OK: MCLK=38 BCLK=14 WS=13 DIN=12 @ 16000 Hz
```

Y una línea cada 300 ms (en la versión con retención de pico):

```
   -60.2 dB |#.......................|  ventana  -42.1  PICO  -12.3
```

### Niveles esperados

| Situación | Nivel |
|---|---|
| Silencio de sala | −75 a −60 dB |
| Hablando a 1 m | −35 a −20 dB |
| Palmada cerca | −10 a 0 dB |

### Si hay que ajustar la ganancia

Se cambia con la tecla `g` (24 / 30 / 37,5 dB) o editando el registro `0x43`/`0x44`:

- satura (marca 0 dB a cada rato) → bajar;
- casi no se mueve al hablar → subir.

---

## Datos medidos en este equipo

| Métrica | Valor |
|---|---|
| I²C | 0x18 y 0x41 responden |
| ES8311 ID | `0xFD=0x83`, `0xFE=0x11` |
| Tono 440 Hz | fuerte y claro |
| Ruido de fondo | −59 a −61 dBFS |
| Respuesta a palmada | clara |

Con estos resultados se puede afirmar que el hardware de audio está sano, y cualquier fallo
posterior es de software o de red.

---

## Compilación

Ambos sketches incluyen su `partitions.csv`, así que compilan tanto con `Partition Scheme =
Custom` como con `Huge APP`.

| Ajuste | Valor |
|---|---|
| Placa | ESP32S3 Dev Module |
| USB CDC On Boot | Enabled |
| PSRAM | la de tu módulo |
| Monitor | 115200 |
