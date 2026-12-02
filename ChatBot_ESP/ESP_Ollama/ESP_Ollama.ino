/*
 * ESP_Ollama — satélite de voz para un PC con Ollama.
 *
 * La placa NO ejecuta ningún modelo: pone el micrófono, el altavoz y el WiFi.
 * El PC ejecuta Ollama y el servidor `pc_server/satellite.py`.
 *
 * Flujo:
 *   mic  -> PCM16 mono 16 kHz -> WebSocket (binario) -> PC
 *   PC   -> PCM16 mono 16 kHz (ya remuestreado desde 24 kHz) -> altavoz
 *
 * Protocolo:
 *   placa -> PC   binario  bloques de 1024 B (512 muestras, 32 ms)
 *   placa -> PC   texto    {"type":"hello","rate":16000}
 *   PC -> placa   binario  PCM16 16 kHz, tramas de 2048 B (64 ms)
 *   PC -> placa   texto    {"type":"turn_end"} | {"type":"error","msg":...}
 *
 * Hardware: ESP32-S3 N16R8 + módulo LAFVIN (ES8311 = DAC, ES7210 = ADC).
 * PINES: SDA=1 SCL=2 MCLK=38 BCLK=14 WS=13 DIN=12 DOUT=45 PA_EN=48
 *
 * Los dos códecs comparten MCLK/BCLK/WS: un solo bus I2S full-duplex a 16 kHz.
 * La inicialización del ES8311 se copia literal de AudioTest: comprimirla con
 * helpers mask() corrompía registros y dejaba el DAC en silencio.
 */
#include <WiFi.h>
#include <WebSocketsClient.h>
#include <Wire.h>
#include <math.h>
#include "driver/i2s_std.h"
#include "secrets.h"

// --- pines ---------------------------------------------------------------
constexpr int PIN_SDA = 1, PIN_SCL = 2;
constexpr int PIN_MCLK = 38, PIN_BCLK = 14, PIN_WS = 13;
constexpr int PIN_DIN = 12, PIN_DOUT = 45, PIN_PA_EN = 48;

// --- audio ---------------------------------------------------------------
constexpr uint8_t  ES8311 = 0x18, ES7210 = 0x41, DAC_VOL = 0x32;
constexpr uint32_t RATE = 16000;          // bus, micrófono y salida
constexpr size_t   CHUNK = 512;           // muestras por mensaje (32 ms)
constexpr uint32_t DMA_TAIL_MS = 512;     // 8 x 1024 tramas aun en el DMA
constexpr uint32_t MUTE_MS = 250;         // silencio extra tras sonar
constexpr uint32_t PREBUFFER_MS = 300;    // colchón antes de empezar a sonar

#define SALIDA_BYTES (1024 * 1024)        // 1 MB de PSRAM = 16 s
constexpr size_t CAP_TRAMAS = SALIDA_BYTES / 4;

// --- estado --------------------------------------------------------------
WebSocketsClient ws;
i2s_chan_handle_t txH = nullptr, rxH = nullptr;
bool conectado = false;
uint32_t muteUntil = 0;

static int16_t gEstereo[CHUNK * 2];
static int16_t gMono[CHUNK];
static size_t  gAcc = 0;                  // bytes acumulados en gEstereo

static int16_t *gSalida = nullptr;        // PSRAM
static size_t   gTramas = 0;              // tramas escritas
static size_t   gPos = 0;                 // trama en curso
static bool     gPlay = false;
static bool     gTurnoCompleto = false;
static uint32_t gDescartadas = 0;
static uint32_t gUltimoAudio = 0;         // última trama recibida del PC
static uint32_t gEnviados = 0;            // bloques de micrófono enviados
static uint32_t gNivelPico = 0;           // RMS máximo desde el último informe

// --- I2C -----------------------------------------------------------------
// El struct va ANTES de la primera función: Arduino inserta los prototipos al
// principio y, si el tipo aún no existe ahí, el compilador no lo reconoce.
struct Reg { uint8_t r, v; };

static bool wr(uint8_t a, uint8_t r, uint8_t v) {
  Wire.beginTransmission(a);
  Wire.write(r);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}

static int rd(uint8_t a, uint8_t r) {
  Wire.beginTransmission(a);
  Wire.write(r);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(a, (uint8_t)1) != 1) return -1;
  return Wire.available() ? Wire.read() : -1;
}

// --- ES8311 (DAC): secuencia literal, no reordenar ------------------------
static bool es8311Init() {
  bool ok = true;
  const uint8_t A = ES8311;

  ok &= wr(A, 0x01, 0x30);
  ok &= wr(A, 0x02, 0x00);
  ok &= wr(A, 0x03, 0x10);
  ok &= wr(A, 0x16, 0x24);
  ok &= wr(A, 0x04, 0x10);
  ok &= wr(A, 0x05, 0x00);
  ok &= wr(A, 0x0B, 0x00);
  ok &= wr(A, 0x0C, 0x00);
  ok &= wr(A, 0x10, 0x1F);
  ok &= wr(A, 0x11, 0x7F);
  ok &= wr(A, 0x00, 0x80);                    // reset
  delay(20);

  int r = rd(A, 0x00);
  if (r < 0) return false;
  ok &= wr(A, 0x00, (uint8_t)(r & 0xBF));     // SLAVE

  ok &= wr(A, 0x01, 0x3F);

  r = rd(A, 0x01);
  if (r < 0) return false;
  ok &= wr(A, 0x01, (uint8_t)(r & 0x7F));     // MCLK desde el pin

  ok &= wr(A, 0x02, 0x00);
  ok &= wr(A, 0x05, 0x00);
  ok &= wr(A, 0x03, 0x10);
  ok &= wr(A, 0x04, 0x10);
  ok &= wr(A, 0x07, 0x00);
  ok &= wr(A, 0x08, 0xFF);
  ok &= wr(A, 0x06, 0x03);

  r = rd(A, 0x01); if (r >= 0) wr(A, 0x01, (uint8_t)(r & ~0x40));
  r = rd(A, 0x06); if (r >= 0) wr(A, 0x06, (uint8_t)(r & ~0x20));

  ok &= wr(A, 0x13, 0x10);
  ok &= wr(A, 0x1B, 0x0A);
  ok &= wr(A, 0x1C, 0x6A);

  // I2S, 16 bits
  r = rd(A, 0x09); if (r >= 0) wr(A, 0x09, (uint8_t)(r | 0x0C));
  r = rd(A, 0x0A); if (r >= 0) wr(A, 0x0A, (uint8_t)(r | 0x0C));
  r = rd(A, 0x09); if (r >= 0) wr(A, 0x09, (uint8_t)(r & 0xFC));
  r = rd(A, 0x0A); if (r >= 0) wr(A, 0x0A, (uint8_t)(r & 0xFC));

  // modo DECODE (solo DAC)
  r = rd(A, 0x09); if (r >= 0) wr(A, 0x09, (uint8_t)(r & 0xBF));
  r = rd(A, 0x0A); if (r >= 0) wr(A, 0x0A, (uint8_t)((r & 0xBF) | 0x40));

  ok &= wr(A, 0x17, 0xBF);
  ok &= wr(A, 0x0E, 0x02);
  ok &= wr(A, 0x12, 0x00);
  ok &= wr(A, 0x14, 0x1A);
  r = rd(A, 0x14); if (r >= 0) wr(A, 0x14, (uint8_t)(r & ~0x40));
  ok &= wr(A, 0x0D, 0x01);
  ok &= wr(A, 0x15, 0x40);
  ok &= wr(A, 0x37, 0x48);
  ok &= wr(A, 0x45, 0x00);

  ok &= wr(A, DAC_VOL, 0xC0);                 // ~75 % de volumen
  return ok;
}

// --- ES7210 (ADC): MCLK 4,096 MHz, LRCK 16 kHz, SLAVE, 2 micrófonos -------
static void mask731(uint8_t a, uint8_t r, uint8_t m, bool set) {
  const int v = rd(a, r);
  if (v < 0) return;
  wr(a, r, set ? (uint8_t)(v | m) : (uint8_t)(v & ~m));
}

static void nib731(uint8_t a, uint8_t r, uint8_t v) {
  const int x = rd(a, r);
  if (x < 0) return;
  wr(a, r, (uint8_t)((x & 0xF0) | (v & 0x0F)));
}

static bool applyRegs(uint8_t a, const Reg *t, size_t n) {
  bool ok = true;
  for (size_t i = 0; i < n; i++) ok &= wr(a, t[i].r, t[i].v);
  return ok;
}

static bool es7210Init() {
  static const Reg ini[] = {
    {0x00,0xFF},{0x00,0x41},{0x01,0x1F},{0x09,0x30},{0x0A,0x30},
    {0x23,0x2A},{0x22,0x0A},{0x20,0x0A},{0x21,0x2A},
  };
  applyRegs(ES7210, ini, sizeof(ini) / sizeof(ini[0]));
  mask731(ES7210, 0x08, 0x01, false);                 // SLAVE

  static const Reg pwr[] = {
    {0x40,0x43},{0x41,0x70},{0x42,0x70},
    {0x07,0x20},{0x02,0xC1},{0x04,0x01},{0x05,0x00},
    {0x4B,0xFF},{0x4C,0xFF},
  };
  applyRegs(ES7210, pwr, sizeof(pwr) / sizeof(pwr[0]));

  for (uint8_t r = 0x43; r <= 0x46; r++) mask731(ES7210, r, 0x10, false);

  mask731(ES7210, 0x01, 0x0B, false);                 // enciende ADC
  wr(ES7210, 0x4B, 0x00);
  mask731(ES7210, 0x43, 0x10, true);
  mask731(ES7210, 0x44, 0x10, true);
  nib731(ES7210, 0x43, 0x0E);                         // ganancia 37,5 dB
  nib731(ES7210, 0x44, 0x0E);
  mask731(ES7210, 0x11, 0xE0, false);                 // I2S, 16 bits
  mask731(ES7210, 0x11, 0x60, true);
  mask731(ES7210, 0x11, 0xFC, false);

  static const Reg fin[] = {
    {0x12,0x00},{0x01,0x14},{0x06,0x00},{0x40,0x43},
    {0x47,0x00},{0x48,0x00},{0x49,0x00},{0x4A,0x00},
  };
  return applyRegs(ES7210, fin, sizeof(fin) / sizeof(fin[0]));
}

// --- I2S: un solo canal full-duplex --------------------------------------
static bool i2sStart() {
  i2s_chan_config_t ch = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  // 8 x 1024 tramas = 512 ms. Con los 90 ms por defecto el DMA se vaciaba y
  // repetía el último bloque: eso producía el campaneo infinito.
  ch.dma_desc_num = 8;
  ch.dma_frame_num = 1024;
  ch.auto_clear_after_cb = true;
  ch.auto_clear_before_cb = true;

  if (i2s_new_channel(&ch, &txH, &rxH) != ESP_OK) return false;

  i2s_std_config_t cfg = {};
  cfg.clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(RATE);
  cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
  cfg.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,
                                                     I2S_SLOT_MODE_STEREO);
  cfg.gpio_cfg.mclk = (gpio_num_t)PIN_MCLK;
  cfg.gpio_cfg.bclk = (gpio_num_t)PIN_BCLK;
  cfg.gpio_cfg.ws   = (gpio_num_t)PIN_WS;
  cfg.gpio_cfg.dout = (gpio_num_t)PIN_DOUT;
  cfg.gpio_cfg.din  = (gpio_num_t)PIN_DIN;

  if (i2s_channel_init_std_mode(txH, &cfg) != ESP_OK) return false;
  if (i2s_channel_init_std_mode(rxH, &cfg) != ESP_OK) return false;
  if (i2s_channel_enable(txH) != ESP_OK) return false;
  return i2s_channel_enable(rxH) == ESP_OK;
}

// --- salida ---------------------------------------------------------------
static void resetSalida() {
  gTramas = 0;
  gPos = 0;
  gPlay = false;
  gTurnoCompleto = false;
}

// Convierte el PCM mono que llega del PC en tramas estéreo y lo encola.
static void onAudio(const uint8_t *pcm, size_t bytes) {
  const int16_t *in = (const int16_t *)pcm;
  const size_t n = bytes / 2;
  gUltimoAudio = millis();
  for (size_t i = 0; i < n; i++) {
    if (gTramas >= CAP_TRAMAS) { gDescartadas++; break; }
    gSalida[2 * gTramas]     = in[i];
    gSalida[2 * gTramas + 1] = in[i];
    gTramas++;
  }
  if (!gPlay && gTramas >= (size_t)(PREBUFFER_MS * RATE / 1000)) gPlay = true;
}

// Descarta lo capturado mientras sonaba el altavoz.
static void flushRx() {
  size_t r;
  int guard = 64;
  do {
    r = 0;
    i2s_channel_read(rxH, gEstereo, sizeof(gEstereo), &r, 0);
  } while (r > 0 && --guard);
  gAcc = 0;
}

// Escribe en bloques de 50 ms atendiendo el socket entre bloques.
static void drainAudio() {
  if (!gPlay) {
    // El audio ya se vació y 'turn_end' llegó después: hay que cerrar igual.
    // Sin esto gTramas no vuelve a 0 y la condición de silencio del micrófono
    // (gTramas > 0) lo dejaba cerrado PARA SIEMPRE: el equipo funcionaba una
    // vez y luego quedaba sordo. Fue un fallo real y difícil de ver.
    if (gTurnoCompleto) {
      resetSalida();
      muteUntil = millis() + DMA_TAIL_MS + MUTE_MS;
      flushRx();
    }
    return;
  }

  const size_t bloque = 800;
  while (gPos < gTramas) {
    size_t n = gTramas - gPos;
    if (n > bloque) n = bloque;
    size_t escrito = 0;
    const esp_err_t err =
        i2s_channel_write(txH, &gSalida[gPos * 2], n * 4, &escrito, 500);
    gPos += escrito / 4;
    if (err != ESP_OK && escrito == 0) return;
    ws.loop();
  }

  if (gTurnoCompleto) {
    resetSalida();
    muteUntil = millis() + DMA_TAIL_MS + MUTE_MS;   // la cola del DMA aún suena
    flushRx();
    return;
  }

  // Se acabó lo que había en el buffer pero el PC no cerró el turno. Sin esto
  // gTramas nunca volvería a 0 y la condición de silencio del micrófono
  // (gTramas > 0) lo dejaría cerrado para siempre: la placa se quedaba sorda.
  // Pasó de verdad con el saludo, que no enviaba turn_end.
  gPlay = false;
  if (millis() - gUltimoAudio > 600) {
    resetSalida();
    muteUntil = millis() + DMA_TAIL_MS + MUTE_MS;
    flushRx();
  }
}

// --- WebSocket ------------------------------------------------------------
static void onWs(WStype_t type, uint8_t *payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED:
      conectado = true;
      resetSalida();
      muteUntil = 0;
      Serial.println(F("[ws] conectado al PC"));
      ws.sendTXT("{\"type\":\"hello\",\"rate\":16000}");
      break;

    case WStype_DISCONNECTED:
      conectado = false;
      resetSalida();
      Serial.println(F("[ws] desconectado, reintentando…"));
      break;

    case WStype_TEXT: {
      const char *t = (const char *)payload;
      if (strstr(t, "\"heard\"")) {            // primero: el texto oído puede
        Serial.printf("[ws] %.90s\n", t);      // contener cualquier palabra
      } else if (strstr(t, "turn_end")) {
        gTurnoCompleto = true;
      } else if (strstr(t, "rearm")) {
        // El PC lleva segundos sin recibir micrófono: se fuerza el estado de
        // escucha pase lo que pase (cierra salida, quita silencios, vacía RX).
        resetSalida();
        muteUntil = 0;
        flushRx();
        Serial.println(F("[ws] rearm: micrófono reabierto por orden del PC"));
      } else if (strstr(t, "error")) {
        Serial.printf("[ws] error del PC: %.*s\n", (int)(length > 90 ? 90 : length), t);
      }
      break;
    }

    case WStype_BIN:
      if (conectado) onAudio(payload, length);
      break;

    case WStype_ERROR:
      Serial.println(F("[ws] error de protocolo"));
      break;

    default:
      break;
  }
}

// --- micrófono ------------------------------------------------------------
static void streamMic() {
  // Lectura corta (5 ms) acumulando el bloque: el bucle vuelve a ws.loop() a
  // menudo en vez de esperar 32 ms a tener 512 tramas.
  size_t leidos = 0;
  i2s_channel_read(rxH, (uint8_t *)gEstereo + gAcc, sizeof(gEstereo) - gAcc, &leidos, 5);
  gAcc += leidos;
  if (gAcc < sizeof(gEstereo)) return;
  gAcc = 0;

  const size_t frames = CHUNK;

  // Canal fijo (izquierdo) y silencio mientras el asistente habla o queda audio.
  if (!conectado || millis() < muteUntil || gPlay || gTramas > 0) return;

  uint64_t acc = 0;
  for (size_t i = 0; i < frames; i++) {
    gMono[i] = gEstereo[i * 2];
    acc += (int32_t)gMono[i] * gMono[i];
  }
  const uint32_t rms = (uint32_t)sqrtf((float)(acc / frames));
  if (rms > gNivelPico) gNivelPico = rms;
  gEnviados++;
  ws.sendBIN((uint8_t *)gMono, frames * sizeof(int16_t));
}

// --- arranque -------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  // Sin monitor abierto el USB-CDC se llena y cada print espera hasta ~2 s,
  // congelando el bucle. Con timeout 0 descarta y devuelve el control.
  Serial.setTxTimeoutMs(0);
  delay(300);
  Serial.println(F("\n=== ESP_Ollama (satélite de voz) ==="));

  pinMode(PIN_PA_EN, OUTPUT);
  digitalWrite(PIN_PA_EN, HIGH);

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(100000);
  Wire.setTimeOut(50);
  delay(20);

  Wire.beginTransmission(ES8311);
  const bool dac = (Wire.endTransmission() == 0);
  Wire.beginTransmission(ES7210);
  const bool adc = (Wire.endTransmission() == 0);
  Serial.printf("[I2C] ES8311=%s  ES7210=%s\n", dac ? "si" : "NO", adc ? "si" : "NO");
  if (!dac || !adc) {
    Serial.println(F("ERROR: falta un codec. Revisa 5V, GND, SDA=1, SCL=2."));
    while (true) delay(1000);
  }

  gSalida = (int16_t *)ps_malloc(SALIDA_BYTES);
  if (!gSalida) {
    Serial.println(F("ERROR: sin PSRAM. Pon PSRAM = 'OPI PSRAM'."));
    while (true) delay(1000);
  }
  Serial.printf("[psram] buffer %u KB, libre %u KB\n",
                (unsigned)(SALIDA_BYTES / 1024), (unsigned)(ESP.getFreePsram() / 1024));

  if (!i2sStart()) {
    Serial.println(F("ERROR: no se pudo iniciar I2S"));
    while (true) delay(1000);
  }
  es8311Init();
  es7210Init();
  Serial.println(F("[audio] codecs listos a 16 kHz"));

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print(F("[wifi]"));
  for (uint32_t t = millis(); WiFi.status() != WL_CONNECTED && millis() - t < 25000;) {
    delay(500);
    Serial.print('.');
  }
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println(F("\nERROR: sin WiFi. Revisa secrets.h"));
    while (true) delay(1000);
  }
  Serial.printf("\n[wifi] IP %s  RSSI %d dBm\n",
                WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());

  ws.begin(PC_HOST, PC_PORT, "/");
  ws.onEvent(onWs);
  ws.setReconnectInterval(3000);
  ws.enableHeartbeat(15000, 3000, 2);
  Serial.printf("[ws] buscando ws://%s:%u\n", PC_HOST, (unsigned)PC_PORT);
}

void loop() {
  ws.loop();
  streamMic();
  drainAudio();

  // Red de seguridad: si quedara audio en el buffer sin reproducir y no llega
  // nada nuevo, se descarta. Así el micrófono nunca puede quedarse cerrado por
  // un estado inesperado, que es el fallo que dejaba al equipo sordo.
  if (gTramas > 0 && !gPlay && millis() - gUltimoAudio > 3000) {
    resetSalida();
    muteUntil = millis() + DMA_TAIL_MS + MUTE_MS;
    flushRx();
  }

  static uint32_t ultimo = 0;
  if (millis() - ultimo >= 2000) {
    ultimo = millis();
    if (Serial) {
      Serial.printf("[est] %s  mic env %u nivel %u  play %d buf %u mute %d  heap %u KB\n",
                    conectado ? "conectado" : "sin PC",
                    (unsigned)gEnviados, (unsigned)gNivelPico,
                    (int)gPlay, (unsigned)gTramas,
                    (int)(millis() < muteUntil),
                    (unsigned)(ESP.getFreeHeap() / 1024));
      gNivelPico = 0;
    }
  }
}