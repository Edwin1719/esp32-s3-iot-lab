# InfoDash

Panel de información de escritorio con **tres temas rotativos** sobre una pantalla
ST7789 de 240 × 320 px, alimentado por un ESP32-S3 con datos de internet.

```
┌──────────────────────┐      ┌──────────────────────┐      ┌──────────────────────┐
│ CLIMA                │      │ ECONOMIA             │      │ NOTICIAS             │
│                      │      │                      │      │                      │
│  18.2 C              │      │ TRM  COP por USD     │      │  2                   │
│  parcialmente nublado│      │ 3.462                │      │  / 5                 │
│  HUMEDAD     73 %    │      │ +1,37 %  vs ayer     │      │  Corficolombiana     │
│  SENSACION  18.0 C   │      │ ─────────────────    │      │  recomienda un       │
│  MIN / MAX  13 / 23  │      │ EURO      3.776      │      │  aumento del salario │
│  AIRE  35 aceptable  │      │ BITCOIN   211,9 M    │      │  minimo cercano al 8%│
│  SOL  05:46 / 17:39  │      │ ORO /oz    12,6 M    │      │                      │
└──────────────────────┘      └──────────────────────┘      └──────────────────────┘
        15 s                          22 s                         70 s
```

---

## Estado

| Aspecto | Estado |
|---|---|
| Compilación | ✅ 0 errores, 0 advertencias |
| Flash | 1.073.159 B (6 % de 16 MB) |
| RAM estática | 49.084 B (14 % de 320 KB) |
| Framebuffer | 150 KB en **PSRAM** |
| Clima (Open-Meteo) | ✅ verificado |
| Economía (TRM, CoinGecko, Yahoo) | ✅ verificado |
| Noticias (RSS Portafolio) | ✅ verificado |
| Pantalla | ✅ probada con el driver de este proyecto |

> Los cinco endpoints de datos se probaron con respuestas reales. Los valores que
> aparecen en los ejemplos son los que devolvieron esas pruebas.

---

## Arranque rápido

1. Edita `config.h`:
   ```c
   #define WIFI_SSID  "TU_RED"
   #define WIFI_PASS  "TU_CLAVE"
   ```
2. Ajustes de placa en Arduino IDE: **ESP32S3 Dev Module**, **OPI PSRAM**,
   **16MB**, **Custom**, **USB CDC On Boot: Enabled**.
3. Compila y sube.
4. Pulsa **BOOT** para cambiar de tema sin esperar la rotación.

Detalle completo en [docs/configuracion.md](docs/configuracion.md).

---

## Documentación

| Documento | Contenido |
|---|---|
| [docs/hardware.md](docs/hardware.md) | Pines, pantalla, alimentación, cableado |
| [docs/configuracion.md](docs/configuracion.md) | Todas las variables y ajustes del IDE |
| [docs/fuentes-datos.md](docs/fuentes-datos.md) | Las 5 APIs: URL exacta, formato, límites |
| [docs/arquitectura.md](docs/arquitectura.md) | Cómo funciona por dentro y cómo añadir un tema |
| [docs/mejoras-y-variantes.md](docs/mejoras-y-variantes.md) | Mejoras, variantes y casos de uso |

---

## Estructura del código

```
InfoDash/
├── InfoDash.ino      máquina de estados, rotación, botón, red
├── config.h          todo lo configurable
├── pantalla.h/.cpp   driver ST7789 + framebuffer en PSRAM
├── red.h/.cpp        WiFi, NTP, HTTPS
├── ui.h/.cpp         texto, acentos→ASCII, lectura de JSON
├── temas.h           interfaz común de los temas
├── clima.cpp         tema 1
├── economia.cpp      tema 2 (2 páginas)
├── noticias.cpp      tema 3 (carrusel de 5 titulares)
└── partitions.csv    4 MB de app
```

---

## Filosofía del proyecto

1. **Cero dependencias externas de datos.** No se usa ArduinoJson: las respuestas se
   leen buscando claves. Solo se necesita Adafruit GFX.
2. **Un tema no rompe a los demás.** Si la calidad del aire falla, el clima sigue
   mostrándose. Si el RSS cae, clima y economía siguen.
3. **Nunca mostrar un dato viejo como actual.** Un tema que falla se marca y reintenta
   con espera, no se queda congelado mostrando lo último.
4. **Cada archivo hace una cosa.** Ningún archivo pasa de 200 líneas.

---

## Licencia y atribución de datos

| Fuente | Condiciones |
|---|---|
| [Open-Meteo](https://open-meteo.com/) | libre para uso no comercial, sin clave |
| [datos.gov.co](https://www.datos.gov.co/) | datos abiertos del Estado colombiano |
| [CoinGecko](https://www.coingecko.com/) | API pública gratuita, con límite de frecuencia |
| [Yahoo Finance](https://finance.yahoo.com/) | endpoint no documentado: puede cambiar |
| [Portafolio.co](https://www.portafolio.co/) | RSS público de noticias |

**Yahoo no es una API oficial.** Funciona hoy y funcionó en las pruebas, pero no hay
garantía de que siga igual. En [docs/mejoras-y-variantes.md](docs/mejoras-y-variantes.md)
están las alternativas si deja de responder.
