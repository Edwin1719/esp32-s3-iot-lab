/*
  esp32s3-monitor
  Panel web de monitoreo del chip + actualización inalámbrica (OTA).

  Placa: ESP32-S3 (ESP32S3 Dev Module)
  Core:  esp32 by Espressif (3.x)

  Antes de compilar: edita secrets.h con tus datos.
  La PRIMERA subida se hace por cable USB. Las siguientes pueden ser por WiFi.
*/

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoOTA.h>
#include "secrets.h"

#define FW_VERSION "1.0.0"   // cambia este número para comprobar que el OTA funciona
const int LED_PIN = 2;       // LED simple de la placa (indica actividad OTA)

WebServer server(80);

// ---------- Página web ----------

const char PAGINA[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Monitor ESP32-S3</title>
<style>
  body{font-family:sans-serif;max-width:480px;margin:20px auto;padding:0 12px}
  h1{text-align:center}
  .card{background:#f2f2f2;border-radius:10px;padding:14px;margin:10px 0}
  .card b{font-size:26px}
  .alerta{background:#c0392b;color:#fff}
  input{width:70px;font-size:16px}
  @media(prefers-color-scheme:dark){body{background:#111;color:#eee}.card{background:#222}}
</style></head><body>
<h1>Monitor ESP32-S3</h1>
<div class="card" id="tcard">Temperatura del chip<br><b id="temp">--</b> °C<br>
  <small>Alerta sobre <input id="lim" type="number" value="55"> °C</small></div>
<div class="card">Señal WiFi<br><b id="rssi">--</b> dBm</div>
<div class="card">Memoria libre<br><b id="heap">--</b> KB</div>
<div class="card">PSRAM libre<br><b id="psram">--</b> KB</div>
<div class="card">Encendida hace<br><b id="up">--</b></div>
<div class="card">Firmware<br><b id="fw">--</b><br><small id="host"></small></div>
<div id="estado"><small>Conectando...</small></div>
<script>
function fmt(s){var h=Math.floor(s/3600),m=Math.floor(s%3600/60);return h+" h "+m+" min "+(s%60)+" s";}
async function actualizar(){
  try{
    const r=await fetch('/datos'); const d=await r.json();
    temp.textContent=d.temp.toFixed(1);
    rssi.textContent=d.rssi;
    heap.textContent=(d.heap/1024).toFixed(0);
    psram.textContent=(d.psram/1024).toFixed(0);
    up.textContent=fmt(d.uptime);
    fw.textContent="v"+d.fw;
    host.textContent=d.host+".local  |  IP "+d.ip;
    tcard.classList.toggle('alerta', d.temp>parseFloat(lim.value));
    estado.innerHTML="<small>Actualizado: "+new Date().toLocaleTimeString()+"</small>";
  }catch(e){ estado.innerHTML="<small>Sin conexión con la placa</small>"; }
}
actualizar(); setInterval(actualizar,2000);
</script></body></html>
)rawliteral";

// ---------- Rutas ----------

bool autorizado() {
  if (!server.authenticate(WEB_USER, WEB_PASS)) {
    server.requestAuthentication();
    return false;
  }
  return true;
}

void paginaInicio() {
  if (!autorizado()) return;
  server.send_P(200, "text/html", PAGINA);
}

void enviarDatos() {
  if (!autorizado()) return;
  String json = "{";
  json += "\"temp\":" + String(temperatureRead(), 1) + ",";
  json += "\"rssi\":" + String(WiFi.RSSI()) + ",";
  json += "\"heap\":" + String(ESP.getFreeHeap()) + ",";
  json += "\"psram\":" + String(ESP.getFreePsram()) + ",";
  json += "\"uptime\":" + String(millis() / 1000) + ",";
  json += "\"fw\":\"" + String(FW_VERSION) + "\",";
  json += "\"host\":\"" + String(OTA_HOSTNAME) + "\",";
  json += "\"ip\":\"" + WiFi.localIP().toString() + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

// ---------- OTA ----------

void configurarOTA() {
  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);

  ArduinoOTA.onStart([]() {
    Serial.println("OTA: iniciando actualizacion...");
  });
  ArduinoOTA.onEnd([]() {
    digitalWrite(LED_PIN, LOW);
    Serial.println("\nOTA: terminado. Reiniciando...");
  });
  ArduinoOTA.onProgress([](unsigned int progreso, unsigned int total) {
    static int ultimo = -1;
    int pct = progreso / (total / 100);
    if (pct != ultimo && pct % 10 == 0) {   // imprime cada 10 %
      Serial.printf("OTA: %d%%\n", pct);
      ultimo = pct;
    }
    digitalWrite(LED_PIN, (progreso / 4096) % 2);  // el LED parpadea mientras carga
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("OTA error [%u]: ", error);
    if (error == OTA_AUTH_ERROR)         Serial.println("clave incorrecta");
    else if (error == OTA_BEGIN_ERROR)   Serial.println("no pudo iniciar (revisa el esquema de particiones)");
    else if (error == OTA_CONNECT_ERROR) Serial.println("fallo de conexion");
    else if (error == OTA_RECEIVE_ERROR) Serial.println("fallo de recepcion");
    else if (error == OTA_END_ERROR)     Serial.println("fallo al finalizar");
  });

  ArduinoOTA.begin();
}

// ---------- Arduino ----------

void setup() {
  Serial.begin(115200);
  delay(3000);  // tiempo para que el Monitor Serie se reconecte (USB nativo)

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  Serial.printf("\nFirmware v%s\n", FW_VERSION);
  Serial.printf("Conectando a %s\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(OTA_HOSTNAME);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - inicio > 30000) {
      Serial.println("\nSin WiFi. Reiniciando...");
      delay(1000);
      ESP.restart();
    }
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nConectado!");
  Serial.print("Panel: http://");
  Serial.println(WiFi.localIP());
  Serial.printf("OTA listo como: %s (puerto de red en el IDE)\n", OTA_HOSTNAME);

  configurarOTA();

  server.on("/", paginaInicio);
  server.on("/datos", enviarDatos);
  server.begin();
}

void loop() {
  ArduinoOTA.handle();     // atiende las actualizaciones inalámbricas
  server.handleClient();   // atiende el panel web
}
