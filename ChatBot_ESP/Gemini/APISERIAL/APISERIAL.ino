// Requiere: ESP32 Arduino core 3.x y ArduinoJson 7.x
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include "secrets.h"

constexpr char     kUrl[]          = "https://generativelanguage.googleapis.com/v1beta/models/gemini-3.1-flash-lite:generateContent";
constexpr char     kSystemPrompt[] = "Eres un asistente integrado en un microcontrolador ESP32. "
                                     "Responde siempre en español, de forma clara y breve "
                                     "(máximo 3 frases), en texto plano, sin Markdown ni emojis.";
constexpr uint16_t kTimeoutMs      = 15000;
constexpr uint16_t kMaxTokens      = 1024;
constexpr size_t   kMaxMessages    = 8;  // Debe ser par: 8 mensajes = 4 turnos (pregunta + respuesta).

struct Message {
  const char* role;
  String text;
};

WiFiClientSecure client;
HTTPClient http;
Message history[kMaxMessages];
size_t historySize = 0;

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print('.');
  }
  Serial.println("\n[WiFi conectado]");
}

// Guarda un turno completo; si no hay espacio, descarta el más antiguo.
void remember(const String& question, const String& answer) {
  if (historySize + 2 > kMaxMessages) {
    for (size_t i = 2; i < historySize; i++) history[i - 2] = history[i];
    historySize -= 2;
  }
  history[historySize++] = {"user", question};
  history[historySize++] = {"model", answer};
}

void addMessage(JsonArray contents, const char* role, const String& text) {
  JsonObject message = contents.add<JsonObject>();
  message["role"] = role;
  message["parts"][0]["text"] = text;
}

// Devuelve true si hay respuesta válida; en caso contrario, 'answer' contiene el error.
bool askGemini(const String& prompt, String& answer) {
  JsonDocument req;
  req["systemInstruction"]["parts"][0]["text"] = kSystemPrompt;
  req["generationConfig"]["maxOutputTokens"] = kMaxTokens;

  JsonArray contents = req["contents"].to<JsonArray>();
  for (size_t i = 0; i < historySize; i++) addMessage(contents, history[i].role, history[i].text);
  addMessage(contents, "user", prompt);

  String body;
  serializeJson(req, body);

  http.begin(client, kUrl);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("x-goog-api-key", GEMINI_API_KEY);

  const int code = http.POST(body);
  bool ok = false;

  if (code == HTTP_CODE_OK) {
    JsonDocument filter;
    filter["candidates"][0]["content"]["parts"][0]["text"] = true;

    JsonDocument doc;
    const DeserializationError err =
        deserializeJson(doc, http.getString(), DeserializationOption::Filter(filter));

    if (err) {
      answer = String("Error JSON: ") + err.c_str();
    } else {
      const char* text = doc["candidates"][0]["content"]["parts"][0]["text"].as<const char*>();
      ok = text != nullptr;
      answer = ok ? String(text) : String("(respuesta vacía)");
    }
  } else {
    answer = "Error " + String(code) + ": " +
             (code > 0 ? http.getString() : HTTPClient::errorToString(code));
  }

  http.end();
  return ok;
}

void setup() {
  Serial.begin(115200);
  client.setInsecure();   // Sin validación de certificado; ver sección de seguridad del README.
  http.setTimeout(kTimeoutMs);
  http.setReuse(true);

  connectWiFi();
  Serial.println("Escribe tu pregunta (/reset borra el historial):");
}

void loop() {
  if (!Serial.available()) return;

  String prompt = Serial.readStringUntil('\n');
  prompt.trim();
  if (prompt.isEmpty()) return;

  if (prompt == "/reset") {
    historySize = 0;
    Serial.println("[Historial borrado]");
    return;
  }

  connectWiFi();

  String answer;
  if (askGemini(prompt, answer)) remember(prompt, answer);
  Serial.println("Gemini: " + answer);
}
