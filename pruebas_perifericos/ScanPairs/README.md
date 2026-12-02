# ScanPairs — localizar el bus I²C del códec

Prueba **24 pares SDA/SCL** contra las direcciones típicas de códec (`0x18`, `0x40`, `0x41`) y
dice en cuál hay un dispositivo. Recorre todos los pares en segundos porque usa un timeout corto
y solo esas tres direcciones.

## Cuándo usarlo

- El módulo de audio no responde y no sabes si el problema es el bus o el módulo.
- Cambiaste de revisión de shield o de módulo y el pinout documentado ya no aplica.
- Quieres confirmar el bus antes de ejecutar `AudioTest` o `MicTest`.

No inicializa los códecs: solo comprueba que hacen ACK. Para inicializar y reproducir audio, usa
[`../AudioTest`](../AudioTest/) y [`../MicTest`](../MicTest/).

## Por qué no basta `Diagnostic_esp32`

Ese escanea direcciones `0x08–0x77` pero con **SDA=1 / SCL=2 fijos**. `ScanPairs` hace lo
contrario: fija las direcciones del códec y **busca los pines**.

## Ejecutar

```powershell
.\tools\build_upload.ps1 -Project pruebas_perifericos/ScanPairs -Upload -Port COM7
```

Monitor serie a **115200**, final de línea `Nueva línea`. No necesita PSRAM ni partición especial.

## Salida esperada en esta placa

```
=== ScanPairs (rapido) ===
SDA SCL | resultado
--------|----------------------------
  1   2 | ACK 0x18 ACK 0x41
  2   1 | -
...
Total ACK: 2. Mira en que par aparecio.
```

| ACK | Dispositivo |
|---|---|
| `0x18` | ES8311 (DAC) |
| `0x41` | ES7210 (ADC de micrófonos) |

El bus verificado de esta unidad es **SDA 1 / SCL 2** ([`../../docs/pinout.md`](../../docs/pinout.md)).
Si no aparece ningún ACK en ningún par, el problema es de alimentación: mide **5 V y GND en el
módulo**, no en la placa.

## Pines que evita

`0`, `3`, `19`, `20` (USB) · `22–25` (no existen) · `26–37` (flash y PSRAM) · `43`, `44`
(UART0) · `45`, `46` (strapping).
