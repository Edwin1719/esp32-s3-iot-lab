/*
  esp32s3-web-led
  Servidor web para controlar un LED (GPIO 2) desde el navegador.

  Placa: ESP32-S3 (ESP32S3 Dev Module)
  Core:  esp32 by Espressif (probado con 3.3.x)

  Antes de compilar: copia secrets.h.example a secrets.h y completa tus datos.
*/

#include <WiFi.h>
#include <WebServer.h>
#include "secrets.h"

const int LED_PIN = 2;               // LED simple de la placa
const unsigned long WIFI_TIMEOUT_MS = 30000;

bool ledEncendido = false;
WebServer server(80);

// ---------- Utilidades ----------

bool autorizado() {
  if (!server.authenticate(WEB_USER, WEB_PASS)) {
    server.requestAuthentication();
    return false;
  }
  return true;
}

String paginaHTML() {
  String estado = ledEncendido ? "ENCENDIDO" : "APAGADO";
  String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<style>body{font-family:sans-serif;text-align:center;margin-top:40px}";
  html += "a{display:inline-block;padding:20px 40px;margin:10px;font-size:24px;";
  html += "color:white;text-decoration:none;border-radius:10px}";
  html += ".on{background:#2e9e4f}.off{background:#c0392b}</style></head><body>";
  html += "<h1>ESP32-S3</h1><h2>LED: " + estado + "</h2>";
  html += "<a class='on' href='/on'>Encender</a>";
  html += "<a class='off' href='/off'>Apagar</a>";
  html += "</body></html>";
  return html;
}

void redirigirInicio() {
  server.sendHeader("Location", "/");
  server.send(303);
}

// ---------- Rutas ----------

void paginaInicio() {
  if (!autorizado()) return;
  server.send(200, "text/html", paginaHTML());
}

void encender() {
  if (!autorizado()) return;
  ledEncendido = true;
  digitalWrite(LED_PIN, HIGH);
  redirigirInicio();
}

void apagar() {
  if (!autorizado()) return;
  ledEncendido = false;
  digitalWrite(LED_PIN, LOW);
  redirigirInicio();
}

void noEncontrado() {
  server.send(404, "text/plain", "404: ruta no encontrada");
}

// ---------- Arduino ----------

void setup() {
  Serial.begin(115200);
  delay(3000);  // tiempo para que el Monitor Serie se reconecte (USB nativo)

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  Serial.printf("Conectando a %s\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - inicio > WIFI_TIMEOUT_MS) {
      Serial.println("\nNo se pudo conectar al WiFi. Reiniciando...");
      delay(1000);
      ESP.restart();
    }
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nConectado!");
  Serial.print("Abre en el navegador: http://");
  Serial.println(WiFi.localIP());

  server.on("/", paginaInicio);
  server.on("/on", encender);
  server.on("/off", apagar);
  server.onNotFound(noEncontrado);
  server.begin();
}

void loop() {
  server.handleClient();
}
