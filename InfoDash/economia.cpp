// ============================================================================
//  economia.cpp - Tema 2: economia en dos paginas
// ============================================================================
//  PAGINA 1 "COLOMBIA"  todo convertido a pesos
//     TRM y su variacion diaria, euro, bitcoin, oro
//
//  PAGINA 2 "MERCADOS"  en su moneda original
//     Brent, cafe, EUR/USD, bitcoin
//
//  FUENTES (todas gratuitas, sin clave)
//    TRM ......... datos.gov.co  (oficial, datos abiertos de Colombia)
//    BTC y oro ... CoinGecko     (PAXG sigue la onza de oro)
//    Brent, cafe,
//    EUR/USD ..... Yahoo Finance (endpoint chart, sin clave)
// ============================================================================

#include "temas.h"
#include "ui.h"
#include "red.h"
#include "config.h"

static float trm = NAN, trmAyer = NAN;
static float btc = NAN,  btcChg = NAN;
static float oro = NAN,  oroChg = NAN;
static float brent = NAN, brentChg = NAN;
static float cafe = NAN,  cafeChg = NAN;
static float eurusd = NAN, eurusdChg = NAN;

static int pagina = 0;
static uint32_t ultimaPagina = 0;

// ------------------------------------------------------------- formato
// 3461.92 -> "3.461"
static String miles(float v) {
  if (isnan(v)) return "--";
  char raw[24];
  snprintf(raw, sizeof(raw), "%.0f", v);

  String s(raw);
  bool negativo = false;
  if (s.startsWith("-")) { negativo = true; s.remove(0, 1); }

  String r;
  const int n = s.length();
  for (int i = 0; i < n; i++) {
    if (i > 0 && (n - i) % 3 == 0) r += '.';
    r += s[i];
  }
  return negativo ? "-" + r : r;
}

// Coma como separador decimal, que es lo natural en espanol
static String coma(String s) {
  s.replace('.', ',');
  return s;
}

// 211800000 -> "211,8 M"
static String millones(float v) {
  if (isnan(v)) return "--";
  if (v < 1e6f) return miles(v);
  char b[20];
  snprintf(b, sizeof(b), "%.1f", v / 1e6f);
  return coma(String(b)) + " M";
}

static String conSigno(float v, int dec = 1) {
  if (isnan(v)) return "--";
  char b[20];
  snprintf(b, sizeof(b), "%+.*f%%", dec, v);
  return coma(String(b));
}

static uint16_t colorCambio(float v) {
  if (isnan(v)) return C_ETIQUETA;
  return (v >= 0) ? C_OK : C_ALERTA;
}

// ------------------------------------------------------------- Yahoo
// El endpoint chart devuelve "regularMarketPrice" y
// "regularMarketChangePercent" dentro de meta, una sola vez.
static bool yahooPrecio(const char *simbolo, float &precio, float &cambio) {
  String url = String(F("https://query1.finance.yahoo.com/v8/finance/chart/"))
             + simbolo + F("?interval=1d&range=5d");
  String r;
  if (!redGet(url, r)) return false;

  const float p = jsonNumero(r, "\"regularMarketPrice\":");
  if (isnan(p)) return false;

  precio = p;
  cambio = jsonNumero(r, "\"regularMarketChangePercent\":");
  return true;
}

// ------------------------------------------------------------- datos
static bool actualizar() {
  bool ok = false;

  // ---- TRM de hoy y de ayer (misma peticion) ------------------------------
  String u = F("https://www.datos.gov.co/resource/32sa-8pi3.json"
               "?$limit=2&$order=vigenciadesde%20DESC");
  String r;
  if (redGet(u, r)) {
    const String v1 = jsonCadena(r, "\"valor\":");
    if (v1.length()) {
      trm = v1.toFloat();
      ok = true;
      const int p = buscar(r, "\"valor\":", 1);
      if (p > 0) trmAyer = jsonCadena(r, "\"valor\":", p).toFloat();
    }
  }

  // ---- Bitcoin y oro ------------------------------------------------------
  String u2 = F("https://api.coingecko.com/api/v3/simple/price"
                "?ids=bitcoin,pax-gold&vs_currencies=usd&include_24hr_change=true");
  String r2;
  if (redGet(u2, r2)) {
    const int p = buscar(r2, "\"bitcoin\"");
    if (p >= 0) {
      btc    = jsonNumero(r2, "\"usd\":", p);
      btcChg = jsonNumero(r2, "\"usd_24h_change\":", p);
      ok = true;
    }
    const int q = buscar(r2, "\"pax-gold\"", p + 1);
    if (q >= 0) {
      oro    = jsonNumero(r2, "\"usd\":", q);
      oroChg = jsonNumero(r2, "\"usd_24h_change\":", q);
    }
  }

  // ---- Brent, cafe y euro -------------------------------------------------
  if (yahooPrecio("BZ=F", brent, brentChg)) ok = true;
  if (yahooPrecio("KC=F", cafe, cafeChg))   ok = true;
  if (yahooPrecio("EURUSD=X", eurusd, eurusdChg)) ok = true;

  return ok;
}

// ------------------------------------------------------------- tick
static bool tick() {
  if (millis() - ultimaPagina < MS_POR_PAGINA_ECON) return false;
  ultimaPagina = millis();
  pagina = (pagina + 1) % 2;
  return true;
}

// ------------------------------------------------------------- dibujo
static void fila(Panel &p, int y, const char *etiqueta, const String &valor,
                 uint16_t color) {
  p.setTextSize(1);
  p.setTextColor(C_ETIQUETA);
  p.setCursor(10, y + 8);
  p.print(etiqueta);

  p.setTextSize(3);
  p.setTextColor(color);
  p.setCursor(PANTALLA_ANCHO - 10 - valor.length() * 18, y);
  p.print(valor);
}

static void dibujarColombia(Panel &p) {
  p.setTextSize(1);
  p.setTextColor(C_ETIQUETA);
  p.setCursor(10, 34);
  p.print(F("TRM  COP por USD"));

  p.setTextSize(5);
  p.setTextColor(C_VALOR);
  p.setCursor(10, 46);
  p.print(miles(trm));

  // variacion de la TRM respecto a ayer
  if (!isnan(trm) && !isnan(trmAyer) && trmAyer > 0) {
    const float var = (trm - trmAyer) / trmAyer * 100.0f;
    p.setTextSize(1);
    p.setTextColor(colorCambio(var));
    p.setCursor(10, 92);
    p.printf("%s  vs ayer", conSigno(var, 2).c_str());
  }

  separador(p, 112);

  int y = 126;
  fila(p, y, "EURO",  miles(eurusd * trm), C_TEXTO); y += 52;
  fila(p, y, "BITCOIN", millones(btc * trm), C_TEXTO); y += 52;
  fila(p, y, "ORO /oz", millones(oro * trm), C_TEXTO);

  p.setTextSize(1);
  p.setTextColor(C_ETIQUETA);
  p.setCursor(10, PANTALLA_ALTO - 40);
  p.print(F("1/2  valores en pesos"));
}

static void dibujarMercados(Panel &p) {
  int y = 34;

  fila(p, y, "BRENT  USD", coma(String(brent, 2)), C_TEXTO);
  p.setTextSize(1); p.setTextColor(colorCambio(brentChg));
  p.setCursor(PANTALLA_ANCHO - 10 - 8 * 6, y + 30);
  p.printf("%s 24h", conSigno(brentChg).c_str());
  y += 66;

  fila(p, y, "CAFE  USX", coma(String(cafe, 2)), C_TEXTO);
  p.setTextSize(1); p.setTextColor(colorCambio(cafeChg));
  p.setCursor(PANTALLA_ANCHO - 10 - 8 * 6, y + 30);
  p.printf("%s 24h", conSigno(cafeChg).c_str());
  y += 66;

  fila(p, y, "EUR / USD", coma(String(eurusd, 4)), C_TEXTO);
  p.setTextSize(1); p.setTextColor(colorCambio(eurusdChg));
  p.setCursor(PANTALLA_ANCHO - 10 - 8 * 6, y + 30);
  p.printf("%s 24h", conSigno(eurusdChg).c_str());
  y += 66;

  fila(p, y, "BITCOIN  USD", miles(btc), C_TEXTO);

  p.setTextSize(1);
  p.setTextColor(C_ETIQUETA);
  p.setCursor(10, PANTALLA_ALTO - 40);
  p.print(F("2/2  Yahoo Finance y CoinGecko"));
}

static void dibujar(Panel &p) {
  cabecera(p, pagina == 0 ? "ECONOMIA" : "MERCADOS", gHora);

  if (isnan(trm) && isnan(btc) && isnan(brent)) {
    p.setTextSize(2);
    p.setTextColor(C_ETIQUETA);
    p.setCursor(8, 130);
    p.print(F("sin datos economicos"));
    return;
  }

  if (pagina == 0) dibujarColombia(p);
  else             dibujarMercados(p);
}

Tema gEconomia = { "ECONOMIA", MS_ECONOMIA, MS_EN_ECONOMIA, 0, Estado::SinDatos,
                   actualizar, dibujar, tick };
