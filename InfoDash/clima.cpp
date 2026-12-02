// ============================================================================
//  clima.cpp - Tema 1: estado del tiempo y calidad del aire
// ============================================================================
//  Fuente: Open-Meteo (gratuita, sin clave, sin registro)
//    https://open-meteo.com/
//    https://open-meteo.com/en/docs/air-quality-api
// ============================================================================

#include "temas.h"
#include "ui.h"
#include "red.h"
#include "config.h"

static float temp = NAN, sens = NAN, tmin = NAN, tmax = NAN;
static float pm25 = NAN;
static int   hum = -1, wmo = -1, aqi = -1;
static String amanecer = "--:--", atardecer = "--:--";

static const char *descripcionWmo(int c) {
  if (c == 0) return "despejado";
  if (c == 1) return "mayormente claro";
  if (c == 2) return "parcialmente nublado";
  if (c == 3) return "nublado";
  if (c == 45 || c == 48) return "niebla";
  if (c >= 51 && c <= 57) return "llovizna";
  if (c >= 61 && c <= 67) return "lluvia";
  if (c >= 71 && c <= 77) return "nieve";
  if (c >= 80 && c <= 82) return "chubascos";
  if (c == 85 || c == 86) return "chubascos de nieve";
  if (c >= 95) return "tormenta";
  return "sin dato";
}

static const char *textoAqi(int v) {
  if (v < 0) return "--";
  if (v <= 20) return "buena";
  if (v <= 40) return "aceptable";
  if (v <= 60) return "moderada";
  if (v <= 80) return "mala";
  if (v <= 100) return "muy mala";
  return "extrema";
}

static uint16_t colorAqi(int v) {
  if (v < 0) return C_ETIQUETA;
  if (v <= 40) return C_OK;
  if (v <= 60) return C_VALOR;
  return C_ALERTA;
}

// Extrae "HH:MM" de una marca ISO como 2026-11-23T05:46
static String soloHora(const String &iso) {
  const int t = iso.indexOf('T');
  if (t < 0 || t + 5 >= (int)iso.length()) return "--:--";
  return iso.substring(t + 1, t + 6);
}

static bool actualizar() {
  bool ok = false;

  String u = String(F("https://api.open-meteo.com/v1/forecast?latitude=")) + LATITUD
           + F("&longitude=") + LONGITUD
           + F("&current=temperature_2m,relative_humidity_2m,apparent_temperature,weather_code")
           + F("&daily=sunrise,sunset,temperature_2m_max,temperature_2m_min")
           + F("&timezone=") + ZONA + F("&forecast_days=1");

  String r;
  if (redGet(u, r)) {
    // Ojo: el JSON trae primero "current_units" y "daily_units", donde las
    // mismas claves valen textos ("°C", "iso8601"). Hay que buscar dentro de
    // los bloques de datos, no en los de unidades.
    const int pc = buscar(r, "\"current\":{");
    const int pd = buscar(r, "\"daily\":{");

    const float t = jsonNumero(r, "\"temperature_2m\":", pc);
    if (!isnan(t)) {
      temp = t;
      sens = jsonNumero(r, "\"apparent_temperature\":", pc);
      hum  = (int)jsonNumero(r, "\"relative_humidity_2m\":", pc);
      wmo  = (int)jsonNumero(r, "\"weather_code\":", pc);
      tmax = jsonNumero(r, "\"temperature_2m_max\":", pd);
      tmin = jsonNumero(r, "\"temperature_2m_min\":", pd);
      amanecer = soloHora(jsonCadena(r, "\"sunrise\":", pd));
      atardecer = soloHora(jsonCadena(r, "\"sunset\":", pd));
      ok = true;
    }
  }

  // La calidad del aire es un endpoint aparte: si falla, no invalida el clima
  String ua = String(F("https://air-quality-api.open-meteo.com/v1/air-quality?latitude=")) + LATITUD
            + F("&longitude=") + LONGITUD
            + F("&current=pm2_5,european_aqi&timezone=") + ZONA;
  String ra;
  if (redGet(ua, ra)) {
    const int pa = buscar(ra, "\"current\":{");
    aqi  = (int)jsonNumero(ra, "\"european_aqi\":", pa);
    pm25 = jsonNumero(ra, "\"pm2_5\":", pa);
  }
  return ok;
}

static void dibujar(Panel &p) {
  cabecera(p, "CLIMA", gHora);

  if (isnan(temp)) {
    p.setTextSize(2);
    p.setTextColor(C_ETIQUETA);
    p.setCursor(8, 120);
    p.print(F("sin datos del clima"));
    p.setTextSize(1);
    p.setCursor(8, 150);
    p.print(F("reintentando..."));
    return;
  }

  // Temperatura grande
  char buf[40];
  snprintf(buf, sizeof(buf), "%.1f", temp);
  p.setTextSize(6);
  p.setTextColor(C_VALOR);
  p.setCursor(8, 38);
  p.print(buf);

  p.setTextSize(3);
  p.setTextColor(C_VALOR);
  p.setCursor(PANTALLA_ANCHO - 8 - 18, 44);
  p.print(F("C"));

  p.setTextSize(2);
  p.setTextColor(C_TEXTO);
  p.setCursor(8, 92);
  p.print(aAscii(descripcionWmo(wmo)));

  separador(p, 120);

  int y = 132;
  snprintf(buf, sizeof(buf), "%d %%", hum);
  filaEtiqueta(p, y, "HUMEDAD", buf, C_TEXTO); y += 30;

  if (!isnan(sens)) {
    snprintf(buf, sizeof(buf), "%.1f C", sens);
    filaEtiqueta(p, y, "SENSACION", buf, C_TEXTO); y += 30;
  }

  if (!isnan(tmax) && !isnan(tmin)) {
    snprintf(buf, sizeof(buf), "%.0f / %.0f", tmin, tmax);
    filaEtiqueta(p, y, "MIN / MAX", buf, C_TEXTO); y += 30;
  }

  separador(p, y); y += 10;

  if (aqi >= 0) {
    snprintf(buf, sizeof(buf), "%d %s", aqi, textoAqi(aqi));
    filaEtiqueta(p, y, "AIRE", buf, colorAqi(aqi)); y += 30;
  }

  p.setTextSize(1);
  p.setTextColor(C_ETIQUETA);
  p.setCursor(8, y + 4);
  p.print(F("SOL"));
  p.setTextSize(2);
  p.setTextColor(C_TEXTO);
  p.setCursor(60, y);
  p.printf("%s  /  %s", amanecer.c_str(), atardecer.c_str());
}

Tema gClima = { "CLIMA", MS_CLIMA, MS_EN_CLIMA, 0, Estado::SinDatos, actualizar, dibujar, nullptr };
