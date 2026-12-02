/*
 * 01 - Servidor Wi-Fi
 * ===================
 * Punto de acceso + servidor HTTP con API JSON y reinicio remoto.
 *
 * Placa : ESP32-S3 Dev Module (16 MB, PSRAM deshabilitada)
 * Core  : esp32 3.3.11
 *
 * Decisiones de diseño (optimización):
 *  - La página HTML vive en flash (PROGMEM) y se sirve con send_P():
 *    no se copia a RAM ni se construye un String en cada petición.
 *  - El JSON se genera con snprintf() sobre un buffer de pila fijo:
 *    sin asignaciones dinámicas y sin fragmentación del heap.
 *  - Rutas registradas con método HTTP explícito (HTTP_GET).
 *  - Sin delays en loop(): handleClient() se atiende de forma continua.
 */

#include <WiFi.h>
#include <WebServer.h>

namespace {

// ------------------------------------------------------------ configuración

constexpr uint16_t kHttpPort      = 80;
constexpr uint32_t kSerialBaud    = 115200;
constexpr uint32_t kReportMs      = 5000;        // log de estado
constexpr size_t   kJsonCapacity  = 320;

constexpr char kApSsid[]     = "ESP32-S3-LAB";
constexpr char kApPassword[] = "lab12345";       // WPA2: mínimo 8 caracteres
constexpr char kVersion[]    = "1.1.0";          // solo placa, sin periféricos

// ------------------------------------------------------------ estado

WebServer server(kHttpPort);
uint32_t  bootMs       = 0;
uint32_t  lastReportMs = 0;

// ------------------------------------------------------------ recursos

// Servida directamente desde flash: no consume heap.
const char kPage[] PROGMEM = R"HTML(<!doctype html><html lang="es"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32-S3 LAB</title><style>
:root{--bg:#0f172a;--card:#1e293b;--line:#334155;--txt:#e2e8f0;--dim:#94a3b8;--ok:#4ade80}
*{box-sizing:border-box}body{margin:0;padding:24px;background:var(--bg);color:var(--txt);
font-family:system-ui,-apple-system,sans-serif}h1{margin:0;font-size:20px}
.sub{color:var(--dim);font-size:13px;margin:4px 0 20px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:12px}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:14px}
.k{color:var(--dim);font-size:11px;text-transform:uppercase;letter-spacing:.08em}
.v{font-size:22px;font-weight:600;margin-top:6px}
.ok{color:var(--ok)}footer{margin-top:22px;color:#64748b;font-size:12px}
button{background:var(--line);color:var(--txt);border:1px solid #475569;border-radius:10px;
padding:10px 16px;font-size:14px;cursor:pointer}button:hover{background:#475569}
</style></head><body>
<h1>ESP32-S3 LAB</h1><div class="sub" id="sub">conectando...</div>
<div class="grid">
<div class="card"><div class="k">Chip</div><div class="v" id="chip">-</div></div>
<div class="card"><div class="k">Heap libre</div><div class="v" id="heap">-</div></div>
<div class="card"><div class="k">Uptime</div><div class="v" id="uptime">-</div></div>
<div class="card"><div class="k">Clientes</div><div class="v ok" id="clients">-</div></div>
<div class="card"><div class="k">IP</div><div class="v" id="ip">-</div></div>
<div class="card"><div class="k">MAC</div><div class="v" style="font-size:13px" id="mac">-</div></div>
</div>
<footer><button id="rb">Reiniciar placa</button> · actualización cada 2 s</footer>
<script>
const $=id=>document.getElementById(id);
async function tick(){try{
const d=await (await fetch('/api/status')).json();
$('chip').textContent=d.chip;$('heap').textContent=(d.heap/1024).toFixed(0)+' KB';
$('uptime').textContent=d.uptime_s+' s';$('clients').textContent=d.clients;
$('ip').textContent=d.ip;$('mac').textContent=d.mac;$('sub').textContent='en línea';
}catch(e){$('sub').textContent='sin conexión'}}
$('rb').onclick=async()=>{if(!confirm('¿Reiniciar la placa?'))return;
await fetch('/api/reboot');document.body.style.opacity=.4};
tick();setInterval(tick,2000);
</script></body></html>)HTML";

// ------------------------------------------------------------ utilidades

// JSON sin asignaciones dinámicas: buffer de pila + snprintf.
size_t buildStatusJson(char *out, size_t capacity) {
  return snprintf(
      out, capacity,
      "{\"fw\":\"%s\",\"chip\":\"%s\",\"rev\":%u,\"cores\":%u,\"flash_mb\":%u,\"psram\":%u,"
      "\"heap\":%u,\"uptime_s\":%lu,\"clients\":%u,\"ip\":\"%s\",\"mac\":\"%s\"}",
      kVersion, ESP.getChipModel(), ESP.getChipRevision(), ESP.getChipCores(),
      static_cast<unsigned>(ESP.getFlashChipSize() >> 20),
      static_cast<unsigned>(ESP.getPsramSize()),
      static_cast<unsigned>(ESP.getFreeHeap()),
      static_cast<unsigned long>((millis() - bootMs) / 1000),
      WiFi.softAPgetStationNum(),
      WiFi.softAPIP().toString().c_str(),
      WiFi.softAPmacAddress().c_str());
}

void sendJson(int code, const char *body) {
  server.send(code, F("application/json"), body);
}

// ------------------------------------------------------------ handlers

void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", kPage);
}

void handleStatus() {
  char body[kJsonCapacity];
  buildStatusJson(body, sizeof body);
  sendJson(200, body);
}

void handleReboot() {
  sendJson(200, "{\"reboot\":true}");
  server.client().stop();       // cierra la conexión antes de reiniciar
  delay(100);
  ESP.restart();
}

void handleNotFound() {
  sendJson(404, "{\"error\":\"not found\"}");
}

void registerRoutes() {
  server.on("/",             HTTP_GET, handleRoot);
  server.on("/api/status",   HTTP_GET, handleStatus);
  server.on("/api/reboot",   HTTP_GET, handleReboot);
  server.onNotFound(handleNotFound);
}

void startAccessPoint() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);

  while (!WiFi.softAP(kApSsid, kApPassword)) {
    Serial.println(F("ERROR: no se pudo crear el AP, reintentando..."));
    delay(1000);
  }

  Serial.printf_P(PSTR("AP:   %s\n"), kApSsid);
  Serial.printf_P(PSTR("Pass: %s\n"), kApPassword);
  Serial.printf_P(PSTR("URL:  http://%s\n"), WiFi.softAPIP().toString().c_str());
}

}  // namespace

// ------------------------------------------------------------ ciclo de vida

void setup() {
  Serial.begin(kSerialBaud);
  delay(1200);                              // espera al USB CDC
  bootMs = millis();

  Serial.println();
  Serial.printf_P(PSTR("=== 01 - Servidor Wi-Fi v%s ===\n"), kVersion);
  Serial.printf_P(PSTR("Chip: %s rev %u | Flash: %u MB | PSRAM: %u\n"),
                  ESP.getChipModel(), ESP.getChipRevision(),
                  static_cast<unsigned>(ESP.getFlashChipSize() >> 20),
                  static_cast<unsigned>(ESP.getPsramSize()));

  startAccessPoint();
  registerRoutes();
  server.begin();

  Serial.println(F("Servidor HTTP en el puerto 80"));
  Serial.println(F("==========================="));
}

void loop() {
  server.handleClient();                    // nunca bloquear el loop

  const uint32_t now = millis();
  if (now - lastReportMs >= kReportMs) {
    lastReportMs = now;
    Serial.printf_P(PSTR("[%lus] heap=%u clientes=%u\n"),
                    static_cast<unsigned long>((now - bootMs) / 1000),
                    static_cast<unsigned>(ESP.getFreeHeap()),
                    WiFi.softAPgetStationNum());
  }
}
