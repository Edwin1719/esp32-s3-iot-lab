#include "red.h"
#include "config.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>

// ------------------------------------------------------------------- WiFi
bool redConectar(uint32_t timeoutMs) {
  if (WiFi.status() == WL_CONNECTED) return true;

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  const uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) {
    delay(250);
  }

  if (WiFi.status() == WL_CONNECTED) {
    WiFi.setSleep(true);   // ahorra corriente entre peticiones
    Serial.printf("[red] WiFi OK  IP %s  RSSI %d\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
    return true;
  }

  Serial.println(F("[red] WiFi NO conectado"));
  return false;
}

bool redConectado() { return WiFi.status() == WL_CONNECTED; }

// -------------------------------------------------------------------- NTP
bool redSincronizarHora(uint32_t timeoutMs) {
  if (!redConectado()) return false;

  configTime(OFFSET_UTC, 0, "pool.ntp.org", "time.google.com");

  const uint32_t t0 = millis();
  while (millis() - t0 < timeoutMs) {
    time_t ahora = time(nullptr);
    if (ahora > 1700000000) {   // fecha posterior a 2023: hora valida
      Serial.printf("[red] hora sincronizada: %s", ctime(&ahora));
      return true;
    }
    delay(200);
  }
  Serial.println(F("[red] NTP sin respuesta"));
  return false;
}

bool redHora(int &hh, int &mm, int &ss,
             int &dia, int &mes, int &anio, int &diaSemana) {
  const time_t ahora = time(nullptr);
  if (ahora < 1700000000) return false;

  struct tm t;
  localtime_r(&ahora, &t);
  hh = t.tm_hour; mm = t.tm_min; ss = t.tm_sec;
  dia = t.tm_mday; mes = t.tm_mon + 1; anio = t.tm_year + 1900;
  diaSemana = t.tm_wday;
  return true;
}

// ------------------------------------------------------------------ HTTPS
bool redGet(const String &url, String &cuerpo, uint32_t timeoutMs) {
  cuerpo = "";
  if (!redConectado()) {
    if (!redConectar()) return false;
  }

  WiFiClientSecure tls;
  tls.setInsecure();          // datos publicos: no se valida el certificado

  HTTPClient http;
  http.setTimeout(timeoutMs);
  http.setConnectTimeout(timeoutMs);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setUserAgent(F("InfoDash/1.0 (ESP32-S3)"));

  if (!http.begin(tls, url)) {
    Serial.println(F("[red] begin() fallo"));
    return false;
  }

  const int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("[red] HTTP %d en %s\n", code, url.c_str());
    http.end();
    return false;
  }

  cuerpo = http.getString();
  http.end();

  Serial.printf("[red] %u bytes  %s\n", (unsigned)cuerpo.length(), url.c_str());
  return true;
}
