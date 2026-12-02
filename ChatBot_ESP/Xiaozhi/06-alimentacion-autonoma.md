# 06 · Alimentación autónoma (batería)

Cómo alimentar el chatbot sin cable, cuánto dura y qué batería elegir.

> **Aviso de honestidad:** el consumo de este montaje **no se ha medido**. Las cifras de este
> documento son estimaciones basadas en el datasheet del ESP32-S3 y en el consumo típico de
> los códecs. Antes de comprar una batería, mide (ver [Cómo medir](#cómo-medir)).

---

## El problema: este dispositivo nunca duerme

A diferencia de un sensor que despierta cada hora, el chatbot debe mantener la conexión con
el servidor **de forma permanente** para poder responder cuando hablas.

Eso implica:

- WiFi **siempre asociado** (no hay `deep sleep` útil);
- códec y amplificador alimentados;
- micrófono capturando en continuo (detección de la palabra de activación).

Resultado: es un consumo **continuo de ~1 W**, no un consumo de impulsos. La autonomía depende
de la energía total de la batería, no de optimizar despertares.

---

## Presupuesto de energía por componente

No basta con el ESP32: la placa de desarrollo arrastra periféricos que consumen **siempre**,
aunque el chip esté ocioso. Este es el desglose.

### Riel de 3,3 V (regulado por el LDO de la placa)

| Componente | Consumo típico | ¿Siempre activo? |
|---|---|---|
| ESP32-S3 activo, WiFi asociado | 90–110 mA | ✅ |
| PSRAM octal 8 MB | 10–20 mA | ✅ |
| ES8311 (DAC) | 6–10 mA | ✅ |
| ES7210 (ADC, 2 micrófonos) | 10–15 mA | ✅ |
| Puente USB-UART **CH343** | 10–15 mA | ✅ (va soldado) |
| LEDs de la placa | 5–20 mA | ✅ |
| Corriente propia del LDO | ~5 mA | ✅ |
| **Subtotal 3,3 V** | **~140–195 mA** | |

### Riel de 5 V (directo de la alimentación)

| Componente | Consumo típico | ¿Siempre activo? |
|---|---|---|
| Amplificador en reposo | 5–10 mA | ✅ |
| Amplificador reproduciendo (volumen medio) | 100–200 mA | solo al hablar |
| Picos del altavoz | hasta 500 mA | instantes |
| Retroiluminación del TFT | 40–80 mA | si la pantalla está encendida |
| Panel TFT (lógica) | 8–15 mA | si está conectada |
| Cámara OV2640 activa | 100–140 mA | solo si se usa |

### Total en la entrada de 5 V

Hay que convertir: la energía del riel de 3,3 V se paga más cara porque el LDO disipa la
diferencia. Con una eficiencia del ~85 %:

```
I(5V) del riel 3,3 V  =  I(3,3V) × 3,3 / 5 / 0,85  ≈  0,78 × I(3,3V)
```

| Escenario | Corriente @ 5 V | Potencia |
|---|---|---|
| **A. Solo audio, escuchando** | ~130 mA | 0,65 W |
| **A. Solo audio, hablando** | ~250 mA | 1,25 W |
| **B. Con pantalla encendida** | ~240 mA | 1,20 W |
| **C. Con pantalla + cámara activa** | ~380 mA | 1,90 W |

> Estas cifras usan los valores **medios** de cada componente. Los picos de WiFi y del
> altavoz llegan a 500 mA y son los que dimensionan el elevador y la batería, no la media.

### Lo que esto significa

- El **puente USB-UART** y los LEDs se comen ~20–35 mA sin hacer nada útil: es el precio de
  usar una placa de desarrollo en lugar de un diseño propio.
- **La pantalla encendida casi duplica** el consumo respecto a solo audio.
- **La cámara es el periférico más caro** cuando está activa.

### Hoja de cálculo para tus medidas

Rellena esta tabla con el medidor USB y tendrás el dato real:

| Escenario | Medido (mA @ 5 V) | Potencia (W) |
|---|---|---|
| Reposo, sin hablar | | |
| Hablando (media) | | |
| Pico (al hablar fuerte) | | |
| Con pantalla encendida | | |
| Con cámara activa | | |

---

## Consumo estimado (resumen)

| Estado | Corriente @ 5 V | Potencia |
|---|---|---|
| Reposo, WiFi conectado, sin hablar | 110–150 mA | 0,55–0,75 W |
| Grabando/enviando audio | 180–250 mA | 0,9–1,25 W |
| Hablando (altavoz a volumen medio) | 250–400 mA | 1,25–2,0 W |
| Picos de transmisión WiFi + golpe de graves | hasta 500 mA | — |

**Promedio realista para calcular: 200 mA @ 5 V ≈ 1 W.**

---

## Cómo medir

Antes de invertir, dos opciones baratas:

| Método | Coste | Precisión |
|---|---|---|
| **Medidor USB** en línea (entre cargador y placa) | ~5–10 USD | buena, y ves los picos |
| **INA219 / INA226** por I²C con un sketch | ~3 USD | mejor, y permite registrarlo |

Procedimiento:

1. Conecta el medidor y deja el dispositivo **en reposo** 5 minutos → anota mA.
2. Habla y deja que responda varias veces → anota el **pico**.
3. Multiplica los mA medios por 5 V y divide: `horas = Wh_batería / W_consumidos`.

---

## Cálculo de autonomía

Para una batería Li-ion de una celda (3,7 V nominales):

```
Energía útil a 5 V  =  capacidad(Ah) × 3,7 V × 0,85 (eficiencia del elevador)
Autonomía (horas)   =  energía útil / 1 W
```

| Batería | Energía (3,7 V) | Útil a 5 V | Autonomía estimada |
|---|---|---|---|
| 18650 de 2.500 mAh | 9,3 Wh | 7,9 Wh | **~7–9 h** |
| **2 × 18650 en paralelo (5.000 mAh)** | 18,5 Wh | 15,7 Wh | **~15–18 h** |
| LiPo 5.000 mAh | 18,5 Wh | 15,7 Wh | ~15–18 h |
| Power bank 10.000 mAh | 37 Wh | ~31 Wh | **~30–35 h** |
| Power bank 20.000 mAh | 74 Wh | ~63 Wh | ~60–70 h |

> Con pantalla encendida esas cifras se reducen a casi la mitad, y con cámara activa a un
> tercio. El cálculo está en [Presupuesto de energía](#presupuesto-de-energía-por-componente).

> Los power banks suelen anunciar los mAh **a 3,7 V**, no a 5 V. Un banco de "10.000 mAh"
> entrega en la práctica unos 6.000–6.500 mAh a 5 V.

Estas cifras son con **1 W medio**. Ajusta según lo que tengas conectado:

| Configuración | Multiplicador sobre la tabla |
|---|---|
| Solo audio (como está ahora) | ×1 |
| Con pantalla encendida | ÷ 1,8 (dura casi la mitad) |
| Con pantalla + cámara activa | ÷ 2,9 (dura un tercio) |

---

## Opción compacta: batería dentro de una carcasa pequeña

Para un robot de escritorio, un power bank o dos 18650 no caben ni quedan presentables. Lo que
se usa es una **celda LiPo plana** y un **módulo integrado** de carga + protección + elevador.

### La física primero (para no llevarse sorpresas)

El consumo es **~1 W continuo** porque el dispositivo nunca duerme. Una celda pequeña da
**horas, no días**:

```
Autonomía (h) ≈ capacidad(mAh) × 3,7 × 0,85 / 1000 / 1,0 W
```

| Celda LiPo plana | Medidas aprox. | Energía | Autonomía @ 1 W |
|---|---|---|---|
| 1.000 mAh (603450) | 6 × 34 × 50 mm | 3,1 Wh | **~2,5 h** |
| 2.000 mAh (103450) | 10 × 34 × 50 mm | 6,3 Wh | **~5 h** |
| 3.000 mAh (606090) | 6 × 60 × 90 mm | 9,4 Wh | **~8 h** |
| 2 × 2.000 mAh en paralelo | 10 × 34 × 50 mm | 12,6 Wh | **~10 h** |

Con pantalla encendida, divide entre 1,8; con cámara activa, entre 2,9.

### Módulo recomendado: IP5306

Es el integrado que usan los power banks pequeños. Hace **todo** en una placa de ~3 × 3 cm:

- carga la batería por **USB-C**,
- protege contra sobrecarga, sobredescarga y cortocircuito,
- eleva de 3,7 V a **5 V / 2 A**,
- tiene botón e indicadores LED.

```
   LiPo 3,7 V ──► IP5306 ──► 5 V ──► placa ESP32-S3
        │           │
        │           └── USB-C (para recargar)
        └── protección integrada
```

**Ventaja frente a TP4056 + MT3608:** una sola placa, sin ajustar el voltaje de salida a mano
(el error de calibración del elevador es la causa nº 1 de placas quemadas).

> **Ojo con el autoapagado:** algunos módulos IP5306 se apagan si la carga baja de ~50 mA.
> Este dispositivo consume 130–250 mA, así que no debería pasar, pero **verifícalo antes de
> cerrar la carcasa**: deja el robot encendido 10 minutos en silencio y comprueba que sigue vivo.

### Alternativa con más control: TP4056 + elevador

Si ya tienes los módulos o quieres controlar la corriente de carga:

| Componente | Detalle |
|---|---|
| TP4056 **con protección DW01** | carga a 1 A por USB-C |
| MT3608 (o TPS61023) | eleva a 5 V; **ajustar con multímetro antes de conectar** |
| Interruptor | para apagar de verdad |

Ocupa más y requiere calibración, pero es más barato y reparable.

### Cómo estirar la autonomía (por impacto)

| Medida | Ahorro | Dificultad |
|---|---|---|
| **Apagar la retroiluminación del TFT** (o no conectar pantalla) | 40–80 mA | Fácil: un GPIO |
| **No usar la cámara** | 100–140 mA | Fácil |
| Bajar el volumen del altavoz | 50–150 mA en picos | Fácil |
| Desoldar/aislar el CH343 | 10–15 mA | Media |
| Activar *WiFi modem sleep* si el firmware lo permite | 20–40 mA | Requiere recompilar |
| Sustituir la placa DevKit por una de bajo consumo | 30–50 mA | Alta |

Apagar pantalla y cámara, y bajar volumen, puede llevar el consumo de **1,0 W a ~0,55 W**, lo
que **casi duplica** la autonomía sin cambiar la batería.

### El enfoque que recomiendo para escritorio

No pelees por días de autonomía: diseña una **base de carga**.

- El robot lleva su LiPo de 2.000–3.000 mAh → **5–8 h** de conversación.
- Al terminar el día lo dejas en una base con **pogo pins** (o un cable USB-C corto oculto) y
  carga durante la noche.
- La batería solo tiene que cubrir una sesión, no la semana.

Es lo que hacen los robots de escritorio reales: autonomía de horas + recarga cómoda.

### Seguridad en carcasa cerrada

- Usa **siempre** celda con protector o módulo con protección.
- **Deja ventilación**: el elevador y el amplificador se calientan.
- **Fija la celda** con cinta de doble cara y **aísla los cables** para que no se pelen con la
  vibración.
- **No cargues dentro de una carcasa cerrada sin supervisión** las primeras veces.
- Deja accesible el **interruptor** y el **puerto de carga**.

---

## Opciones recomendadas

### Opción 1 · Power bank (la más simple)

**Para qué:** uso en casa, pruebas, talleres. Cero electrónica.

- Requisito: salida **5 V / 2 A** como mínimo, y que **no se apague sola** por baja carga
  (muchos bancos se autoapagan cuando el consumo cae por debajo de ~50 mA; aquí el consumo es
  mayor, así que normalmente no pasa).
- Conectas el cable USB-C a la placa y listo.
- Ventaja: ya incluye protección, carga y regulación.
- Inconveniente: bulto y no es "integrado".

### Opción 2 · 18650 + cargador + elevador (la integrada)

**Para qué:** un dispositivo autónomo de verdad, dentro de una caja.

| Componente | Función | Nota |
|---|---|---|
| 2 × **18650** 2.500–3.500 mAh (paralelo) | energía | usa celdas nuevas y de marca |
| **TP4056 con protección DW01** | cargar y proteger | imprescindible la versión **con protección** |
| **Elevador 5 V** (MT3608 o TPS61023) | 3,7 V → 5 V | ajusta a 5,0 V **antes** de conectar la placa |
| Interruptor | encendido/apagado | evita consumo residual |
| Portafusibles + fusible 1 A | seguridad | barato, evita incendios |

**Conexión:**

```
18650 (paralelo) ──► TP4056 (B+/B-) ──► salida OUT+/OUT- ──► elevador 5V ──► placa (5V y GND)
                              │
                              └── USB para cargar
```

**Autonomía esperada: ~15–18 h.**

> Nunca conectes las baterías en serie a la placa: 7,4 V la destruye. Siempre en paralelo, o
> en serie **con un reductor** a 5 V.

### Opción 3 · Mejorar la eficiencia (para varios días)

Aquí no basta la batería: hay que bajar el consumo.

| Medida | Ahorro estimado |
|---|---|
| Placa sin puente USB-UART (o desoldarlo) | 10–20 mA |
| Bajar el volumen del altavoz | 50–200 mA en picos |
| Quitar la pantalla o apagar la retroiluminación | 20–80 mA |
| Activar *WiFi modem sleep* si el firmware lo permite | 20–40 mA medios |
| Usar una placa ESP32-S3 de bajo consumo en vez del DevKit | 30–50 mA |

Con 50 mA menos, la autonomía sube un 25–30 %.

---

## Advertencias de seguridad

- **Usa celdas con protección o un BMS.** Un Li-ion sin protección puede inflamarse.
- **No cargues y uses a la vez** con el TP4056 si no lo soporta; muchos se calientan.
- **Verifica la salida del elevador con multímetro antes de conectar la placa.** Si sale a
  6–7 V por un potenciómetro mal ajustado, quemas el ESP32.
- **No dejes la carga sin vigilancia** las primeras veces.
- **Aísla los contactos** de las 18650 dentro de la caja.
- El módulo de audio pide **5 V**: no lo alimentes con 3,7 V directos, el amplificador rendirá
  mal y el códec puede no arrancar.

---

## Qué NO usar

| Opción | Por qué no |
|---|---|
| Pila de 9 V | capacidad ridícula (~500 mAh), no dura ni una hora |
| 4 × AA alcalinas | 6 V que caen a 4,5 V; el elevador no hace falta pero la capacidad útil es baja |
| Batería de móvil reciclada sin BMS | riesgo de incendio |
| Panel solar pequeño (5 V, 1 W) | no cubre ni el 30 % del consumo continuo |
| Supercondensadores | autonomía de minutos |

---

## Resumen de la recomendación

| Si quieres… | Elige |
|---|---|
| Empezar hoy, sin soldar | **Power bank 10.000 mAh, salida 5 V/2 A** → ~1 día |
| **Robot de escritorio con carcasa pequeña** | **LiPo plana 2.000–3.000 mAh + módulo IP5306** → 5–8 h + recarga por USB-C |
| Un dispositivo integrado pero con más horas | **2 × 18650 + TP4056 (con protección) + elevador 5 V** → ~15–18 h |
| Varios días de autonomía | Bajar consumo + **power bank 20.000 mAh** → ~2–3 días |
| Semanas | No es viable con esta placa: requiere rediseño de hardware y *deep sleep* con despertar por palabra |

---

## Lo que falta para cerrar esto

1. **Medir** el consumo real con un medidor USB (5 minutos).
2. Con ese dato, recalcular la tabla con números propios.
3. Decidir entre power bank (rápido) o 18650 (integrado).

Cuando tengas la medida, actualiza este documento: las estimaciones dejarán de serlo.
