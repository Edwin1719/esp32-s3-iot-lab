# Fuentes de datos

Las cinco APIs que usa el panel, con la URL exacta, el formato de respuesta y lo que
devuelven realmente. Todas son **gratuitas y sin clave**.

---

## Resumen

| Tema | Dato | Fuente | Peticiones | Tamaño |
|---|---|---|---|---|
| Clima | tiempo actual + sol | Open-Meteo | 1 | ~774 B |
| Clima | calidad del aire | Open-Meteo AQ | 1 | ~367 B |
| Economía | TRM hoy y ayer | datos.gov.co | 1 | ~241 B |
| Economía | BTC + oro | CoinGecko | 1 | ~123 B |
| Economía | Brent, café, EUR/USD | Yahoo Finance | 3 | ~1,6 KB c/u |
| Noticias | 5 titulares | RSS Portafolio | 1 | ~12 KB |

**Total: 8 peticiones cada 15 minutos** (unas 32 por hora, ~60 KB).

---

## 1. Open-Meteo — clima

```
https://api.open-meteo.com/v1/forecast
  ?latitude=4.711&longitude=-74.072
  &current=temperature_2m,relative_humidity_2m,apparent_temperature,weather_code
  &daily=sunrise,sunset,temperature_2m_max,temperature_2m_min
  &timezone=America%2FBogota&forecast_days=1
```

Respuesta real:

```json
"current_units":{"time":"iso8601","temperature_2m":"°C",...},
"current":{"time":"2026-11-23T15:00","temperature_2m":18.2,
           "relative_humidity_2m":73,"apparent_temperature":18.0,"weather_code":80},
"daily":{"time":["2026-11-23"],
         "sunrise":["2026-11-23T05:46"],"sunset":["2026-11-23T17:39"],
         "temperature_2m_max":[22.9],"temperature_2m_min":[12.7]}
```

> ⚠️ **Trampa resuelta:** el JSON trae primero `current_units` y `daily_units`, donde las
> **mismas claves** valen textos (`"°C"`, `"iso8601"`). Hay que buscar dentro de
> `"current":{` y `"daily":{`, no desde el principio del documento. Fue el primer bug del
> proyecto: el parser leía `"°C"` y devolvía `NaN`.

`weather_code` es un código WMO. La tabla completa está en `clima.cpp`:

| Código | Significado |
|---|---|
| 0 | despejado |
| 1–3 | de mayormente claro a nublado |
| 45, 48 | niebla |
| 51–57 | llovizna |
| 61–67 | lluvia |
| 71–77 | nieve |
| 80–82 | chubascos |
| 95+ | tormenta |

## 2. Open-Meteo Air Quality

```
https://air-quality-api.open-meteo.com/v1/air-quality
  ?latitude=4.711&longitude=-74.072
  &current=pm2_5,european_aqi&timezone=America%2FBogota
```

```json
"current":{"time":"2026-11-23T15:00","pm2_5":9.9,"pm10":10.2,"european_aqi":35}
```

Misma trampa de `current_units`, resuelta igual.

Escala EAQI usada en el panel:

| Valor | Texto | Color |
|---|---|---|
| ≤ 20 | buena | verde |
| 21–40 | aceptable | verde |
| 41–60 | moderada | amarillo |
| 61–80 | mala | rojo |
| > 80 | muy mala / extrema | rojo |

## 3. datos.gov.co — TRM oficial

```
https://www.datos.gov.co/resource/32sa-8pi3.json?$limit=2&$order=vigenciadesde%20DESC
```

```json
[{"valor":"3461.92","unidad":"COP",
  "vigenciadesde":"2026-11-21T00:00:00.000","vigenciahasta":"2026-11-23T00:00:00.000"},
 {"valor":"3415.1","unidad":"COP","vigenciadesde":"2026-11-20T00:00:00.000", ...}]
```

| Detalle | Valor |
|---|---|
| Dataset | `32sa-8pi3` (Serie histórica TRM) |
| Se piden | 2 registros |
| Uso | el primero es la TRM vigente, el segundo la anterior |
| Variación | se calcula en el panel: `(hoy − ayer) / ayer × 100` |

**Un solo request da el dato y su variación.** No hay que pedir nada extra.

## 4. CoinGecko — Bitcoin y oro

```
https://api.coingecko.com/api/v3/simple/price
  ?ids=bitcoin,pax-gold&vs_currencies=usd&include_24hr_change=true
```

```json
{"bitcoin":{"usd":61204,"usd_24h_change":0.907},
 "pax-gold":{"usd":3630.85,"usd_24h_change":2.439}}
```

| Detalle | Valor |
|---|---|
| `bitcoin` | precio en USD y variación 24 h |
| `pax-gold` | oro tokenizado: **1 PAXG ≈ 1 onza troy** |
| Ventaja | dos activos en **una** petición |
| Límite | ~10–30 llamadas/minuto en el plan gratuito |

**Por qué PAXG y no una API de metales:** las APIs de metales piden clave o son de pago.
PAXG sigue el precio de la onza con muy poca desviación y ya viene en la misma respuesta
que el Bitcoin.

## 5. Yahoo Finance — Brent, café, EUR/USD

```
https://query1.finance.yahoo.com/v8/finance/chart/BZ=F?interval=1d&range=5d
https://query1.finance.yahoo.com/v8/finance/chart/KC=F?interval=1d&range=5d
https://query1.finance.yahoo.com/v8/finance/chart/EURUSD=X?interval=1d&range=5d
```

Los valores se leen de `meta`:

```json
"regularMarketPrice":86.68,
"regularMarketChangePercent":-3.635
```

| Símbolo | Activo | Valor observado |
|---|---|---|
| `BZ=F` | Brent (petróleo) | 86,68 USD (−3,64 %) |
| `KC=F` | Café (ICE) | 267,35 (−0,43 %) |
| `EURUSD=X` | Euro / dólar | 1,0906 (−0,62 %) |
| `GC=F` | Oro (futuros COMEX) | 3.640,70 — alternativa a PAXG |

> ⚠️ **Yahoo no es una API oficial.** Es un endpoint interno que funciona hoy, respondió en
> todas las pruebas y no pide clave, pero no hay garantía de continuidad. Si algún día
> devuelve 401 o 429, la alternativa es PAXG en CoinGecko (oro) y quedarse sin Brent y café,
> o montar un proxy propio.

### Cálculos en pesos

| Dato | Fórmula |
|---|---|
| Euro en COP | `EUR/USD × TRM` |
| Bitcoin en COP | `BTC_USD × TRM` |
| Oro en COP | `PAXG_USD × TRM` |

Se calculan en el panel con la TRM oficial, así que **no dependen de una fuente extra**.

## 6. Portafolio — noticias

```
https://www.portafolio.co/rss/economia.xml
```

```xml
<item>
  <title>Corficolombiana recomienda un aumento del salario mínimo cercano al 8%...</title>
  <pubDate>2026-11-23T14:14:10-05:00</pubDate>
  <description>La firma advierte que...</description>
</item>
```

| Detalle | Valor |
|---|---|
| Tamaño | ~12 KB |
| Titulares usados | los **5 primeros** |
| Extracción | buscar `<item>` y luego `<title>` |
| Limpieza | CDATA, entidades HTML, acentos → ASCII, corte a 160 chars |

**No se usa un parser XML**: sería más código y más memoria para extraer seis cadenas.
Con búsqueda de texto es suficiente y robusto para un feed de estructura estable.

Otros feeds que funcionan igual (basta cambiar la URL):

| Feed | URL |
|---|---|
| Portafolio — economía | `https://www.portafolio.co/rss/economia.xml` |
| Portafolio — negocios | `https://www.portafolio.co/rss/negocios.xml` |
| El Tiempo — Colombia | `https://www.eltiempo.com/rss/colombia.xml` |

---

## Fuentes descartadas

| Fuente | Motivo |
|---|---|
| stooq (oro) | el CSV devolvió **404** en la prueba |
| IPC / inflación en datos.gov.co | solo hay series históricas de Cali 1954–2016 |
| TRM vía Superfinanciera | endpoint inestable |
| APIs con clave (OpenWeather, metals-api) | la clave caduca y el panel se queda mudo |
| GNews / NewsAPI | clave obligatoria y límite de 100 llamadas/día |
