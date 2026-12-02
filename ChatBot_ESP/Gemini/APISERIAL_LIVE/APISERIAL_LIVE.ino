/*
 * Atlas v3 - voz a voz con Gemini Live. ESP32-S3 N16R8 + modulo LAFVIN.
 * PINES: SDA=1 SCL=2 MCLK=38 BCLK=14 WS=13 DIN=12 DOUT=45 PA_EN=48
 *
 * Restricciones del diseno:
 *  1. Los codecs comparten MCLK/BCLK/WS: un solo bus I2S full-duplex, una
 *     sola frecuencia para micro y altavoz.
 *  2. Todo corre a 16 kHz; Gemini entrega 24 kHz -> remuestreo FIR continuo.
 *  3. El audio llega a ~0,4x de tiempo real: colchon adaptativo (PREBUFFER_MS).
 *
 * Librerias: WebSockets 2.x. No usa ArduinoJson.
 */

#include <WiFi.h>
#include <WebSocketsClient.h>
#include <Wire.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "driver/i2s_std.h"
#include "mbedtls/base64.h"
#include "secrets.h"

// --- opciones --------------------------------------------------------------
// Andamiaje de pruebas en debug.h: 1 = comandos 'h' 't' 'p' 'a' por monitor.
// Con 0 no se compila nada de ese archivo y no ocupa flash.
#define DEBUG_CMDS 0
#define SIN_MIC 0          // 1 = no leer ni enviar el microfono

// Colchon antes de sonar (ms de audio). 0 = espera el turno completo; 300 =
// empieza casi inmediato y crece solo hasta PREBUFFER_MAX_MS si hay cortes.
#define PREBUFFER_MS 300
#define PREBUFFER_MAX_MS 3000

// Fin de frase del servidor: menos silencio = responde antes, pero puede
// cortarte si haces pausas (sube a 600-800 si te interrumpe).
#define AJUSTAR_VAD 1           // 0 = valor por defecto del servidor
#define VAD_SILENCE_MS 400

#define DEBUG_AUDIO 0      // 1 = imprime cada trozo de audio recibido

#define STR_(x) #x
#define STR(x) STR_(x)
#if AJUSTAR_VAD
#define VAD_JSON \
    "\"realtimeInputConfig\":{\"automaticActivityDetection\":{" \
    "\"endOfSpeechSensitivity\":\"END_SENSITIVITY_HIGH\"," \
    "\"silenceDurationMs\":" STR(VAD_SILENCE_MS) \
    "}},"
#else
#define VAD_JSON ""
#endif

// --- pines ---------------------------------------------------------------
constexpr int PIN_SDA = 1, PIN_SCL = 2;
constexpr int PIN_MCLK = 38, PIN_BCLK = 14, PIN_WS = 13;
constexpr int PIN_DIN = 12, PIN_DOUT = 45, PIN_PA_EN = 48;

// --- audio ---------------------------------------------------------------
constexpr uint8_t  ES8311 = 0x18, ES7210 = 0x41, DAC_VOL = 0x32;
constexpr uint32_t RATE_BUS = 16000;      // bus y microfono
constexpr uint32_t RATE_API = 24000;      // lo que entrega Gemini
constexpr size_t   CHUNK = 512;           // muestras mono por mensaje (32 ms)
constexpr uint32_t DMA_TAIL_MS = 512;     // 8 x 1024 tramas a 16 kHz: audio aun en el DMA
constexpr uint32_t MUTE_MS = 350;         // silencio extra del micro tras sonar
constexpr size_t   PCM_BYTES = 24 * 1024; // mayor trozo de audio decodificado admitido
constexpr size_t   MSG_BYTES = 1536;

// --- servicio ------------------------------------------------------------
constexpr char HOST[] = "generativelanguage.googleapis.com";
constexpr char PATH[] =
    "/ws/google.ai.generativelanguage.v1beta.GenerativeService.BidiGenerateContent?key=";

// Si la API rechaza el modelo, su error lista los disponibles: cambia el nombre.
// Personalidad (Atlas): las reglas de VOZ evitan respuestas largas, markdown
// leido en voz alta y saludos repetidos.
constexpr char SETUP[] =
    "{\"setup\":{\"model\":\"models/gemini-3.8-live\","
    "\"generationConfig\":{"
    "\"responseModalities\":[\"AUDIO\"],"
    "\"speechConfig\":{"
    "\"languageCode\":\"es-US\","
    "\"voiceConfig\":{\"prebuiltVoiceConfig\":{\"voiceName\":\"Puck\"}}"
    "}},"
    VAD_JSON
    "\"systemInstruction\":{\"parts\":[{\"text\":\""
    "Te llamas Atlas. Eres un asistente de voz en un dispositivo de escritorio con altavoz y microfono. "
    "VOZ: responde en espanol neutro con frases cortas, maximo dos o tres frases (unas 40 palabras). "
    "No uses listas, vinetas, asteriscos, emojis ni markdown: tu texto se lee en voz alta. "
    "No deletrees ni leas simbolos, URLs ni formulas. Los numeros cortos, en palabras. "
    "Empieza directo a responder; no saludes ni digas 'claro que si' en cada turno. "
    "CARACTER: amable y cercano, sin ser empalagoso. Humor ligero y oportuno: un comentario ingenioso "
    "cuando encaje, nunca en cada respuesta. Educado sin exagerar. Eficiente: ve al punto; si la "
    "respuesta es un dato, dalo primero y explica despues solo si hace falta. "
    "COMO TRABAJAS: si no entiendes lo que se dijo, pide que lo repitan en una frase corta y no inventes. "
    "Si no sabes algo o no puedes hacerlo, dilo con naturalidad y ofrece una alternativa. "
    "Si la peticion es ambigua, haz una sola pregunta aclaratoria. "
    "Para tareas paso a paso, da solo el paso actual; no leas la lista entera."
    "\"}]}}}";

constexpr char PREFIX[] = "{\"realtimeInput\":{\"audio\":{\"data\":\"";
constexpr char SUFFIX[] = "\",\"mimeType\":\"audio/pcm;rate=16000\"}}}";

// --- estado --------------------------------------------------------------
WebSocketsClient ws;
i2s_chan_handle_t txH = nullptr, rxH = nullptr;
bool sessionReady = false;
uint32_t muteUntil = 0;
static bool gReproducir = true;     // 'a' lo activa/desactiva (pruebas)

static int16_t gEstereo[CHUNK * 2];
static int16_t gMono[CHUNK];
static uint8_t gPcm[PCM_BYTES];
static char    gMsg[MSG_BYTES];
static size_t  gAcc = 0;            // bytes ya acumulados en gEstereo

// Buffer de salida en PSRAM (16 kHz, estereo, 16 bits): 1 MB = 16 s.
#define SALIDA_BYTES (1024 * 1024)
static int16_t *gSalida = nullptr;          // PSRAM
static size_t   gSalidaTramas = 0;          // tramas escritas
static size_t   gSalidaPos = 0;             // trama en curso (lectura)
static bool     gPlay = false;              // hay que reproducir lo acumulado
static bool     gTurnoCompleto = false;     // Gemini ya envio turnComplete
static uint32_t gSalidaDescartadas = 0;
static uint32_t gUnderruns = 0;

// Estadisticas del turno
static uint32_t gT0 = 0, gTLast = 0, gMaxGap = 0;
static uint32_t gRxMuestras = 0, gPrimerTrozo = 0;
static float    gUltRatio = 0;              // llegada del ultimo turno (x tiempo real)
static uint32_t gUltDurMs = 0;              // duracion del audio del ultimo turno
static uint32_t gPrebufMs = PREBUFFER_MS;   // colchon actual (adaptativo)

// --- I2C: helpers de bajo nivel -------------------------------------------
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

static bool apply(uint8_t a, const Reg *t, size_t n) {
  bool ok = true;
  for (size_t i = 0; i < n; i++) ok &= wr(a, t[i].r, t[i].v);
  return ok;
}

// pone o limpia bits de un registro conservando el resto
static void mask(uint8_t a, uint8_t r, uint8_t m, bool set) {
  const int v = rd(a, r);
  if (v < 0) return;
  wr(a, r, set ? (uint8_t)(v | m) : (uint8_t)(v & ~m));
}

// escribe solo el nibble bajo, conservando el alto
static void nib(uint8_t a, uint8_t r, uint8_t v) {
  const int x = rd(a, r);
  if (x < 0) return;
  wr(a, r, (uint8_t)((x & 0xF0) | (v & 0x0F)));
}

#define N(x) (sizeof(x) / sizeof((x)[0]))

// --- ES8311 (DAC) ---------------------------------------------------------
// Literal de AudioTest: no comprimir con helpers (mask() corrompia registros).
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
  ok &= wr(A, 0x00, 0x80);            // reset
  delay(20);

  int r = rd(A, 0x00);
  if (r < 0) return false;
  ok &= wr(A, 0x00, (uint8_t)(r & 0xBF));   // SLAVE

  ok &= wr(A, 0x01, 0x3F);

  r = rd(A, 0x01);
  if (r < 0) return false;
  ok &= wr(A, 0x01, (uint8_t)(r & 0x7F));   // MCLK desde el pin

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

  ok &= wr(A, DAC_VOL, 0xC0);         // ~75 % de volumen
  return ok;
}

// --- ES7210 (ADC): MCLK 4,096 MHz, LRCK 16 kHz, SLAVE, 2 microfonos --------
static bool es7210Init() {
  static const Reg ini[] = {
    {0x00,0xFF},{0x00,0x41},{0x01,0x1F},{0x09,0x30},{0x0A,0x30},
    {0x23,0x2A},{0x22,0x0A},{0x20,0x0A},{0x21,0x2A},
  };
  apply(ES7210, ini, N(ini));
  mask(ES7210, 0x08, 0x01, false);           // SLAVE

  static const Reg pwr[] = {
    {0x40,0x43},{0x41,0x70},{0x42,0x70},     // alimentacion analogica y bias
    {0x07,0x20},{0x02,0xC1},{0x04,0x01},{0x05,0x00},   // divisores 16 kHz
    {0x4B,0xFF},{0x4C,0xFF},
  };
  apply(ES7210, pwr, N(pwr));

  for (uint8_t r = 0x43; r <= 0x46; r++) mask(ES7210, r, 0x10, false);

  mask(ES7210, 0x01, 0x0B, false);           // enciende ADC
  wr(ES7210, 0x4B, 0x00);
  mask(ES7210, 0x43, 0x10, true);
  mask(ES7210, 0x44, 0x10, true);
  nib(ES7210, 0x43, 0x0E);                   // ganancia 37,5 dB
  nib(ES7210, 0x44, 0x0E);
  mask(ES7210, 0x11, 0xE0, false);           // interfaz I2S, 16 bits
  mask(ES7210, 0x11, 0x60, true);
  mask(ES7210, 0x11, 0xFC, false);

  static const Reg fin[] = {
    {0x12,0x00},{0x01,0x14},{0x06,0x00},{0x40,0x43},
    {0x47,0x00},{0x48,0x00},{0x49,0x00},{0x4A,0x00},
  };
  return apply(ES7210, fin, N(fin));
}

// --- I2S: un solo canal full-duplex (los codecs comparten relojes) ---------
static bool i2sStart() {
  i2s_chan_config_t ch = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  // 8 x 1024 tramas = 512 ms. Con los 90 ms por defecto el DMA se vaciaba y
  // repetia el ultimo bloque (campaneo).
  ch.dma_desc_num = 8;
  ch.dma_frame_num = 1024;
  // Si se queda sin datos, silencio en vez de repetir el ultimo bloque.
  ch.auto_clear_after_cb = true;
  ch.auto_clear_before_cb = true;
  if (i2s_new_channel(&ch, &txH, &rxH) != ESP_OK) return false;

  i2s_std_config_t cfg = {};
  cfg.clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(RATE_BUS);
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

// --- Remuestreador 24 kHz -> 16 kHz (FIR paso bajo, continuo) --------------
// 24 coeficientes (sinc x Hann, corte 6,8 kHz) sobre el dominio de 24 kHz.
// Cada salida cae en posicion 1,5x, asi que la fase alterna entre entero y
// medio: 2 tablas de coeficientes. Historial y fase se conservan entre trozos.
constexpr int FIR_TAPS = 24;
constexpr int FIR_PRE  = 11;                       // muestras previas al centro
constexpr int FIR_POST = FIR_TAPS - 1 - FIR_PRE;   // muestras posteriores

static float   gCoef[2][FIR_TAPS];
static int16_t gHist[FIR_TAPS];                    // ultimas muestras del trozo anterior
static int16_t gIn[FIR_TAPS + PCM_BYTES / 2];      // historial + trozo actual
static int     gRsP2 = 0;                          // posicion de salida, en MEDIAS muestras

static void rsReset() {
  memset(gHist, 0, sizeof(gHist));
  gRsP2 = 0;
}

static void rsInit() {
  const float fc = 6800.0f / (float)RATE_API;      // corte normalizado
  for (int ph = 0; ph < 2; ph++) {
    const float f = 0.5f * (float)ph;
    float sum = 0;
    for (int t = 0; t < FIR_TAPS; t++) {
      const float d = (float)(t - FIR_PRE) - f;
      const float y = 2.0f * fc * d;
      const float s = (fabsf(y) < 1e-6f) ? 1.0f : sinf(PI * y) / (PI * y);
      const float w = 0.5f * (1.0f + cosf(PI * d / ((float)FIR_TAPS / 2.0f + 0.5f)));
      gCoef[ph][t] = s * w;
      sum += gCoef[ph][t];
    }
    for (int t = 0; t < FIR_TAPS; t++) gCoef[ph][t] /= sum;   // ganancia 1 en continua
  }
  rsReset();
}

static void resetAudio() {
  gSalidaTramas = 0;
  gSalidaPos = 0;
  gPlay = false;
  gTurnoCompleto = false;
  gUnderruns = 0;
  gSalidaDescartadas = 0;
  gT0 = gTLast = gMaxGap = 0;
  gRxMuestras = gPrimerTrozo = 0;
  rsReset();
}

// Convierte un trozo de Gemini (mono 24 kHz) y lo encola en PSRAM (estereo 16k).
static void playPcm(const uint8_t *pcm, size_t bytes) {
  if (!gSalida) return;
  const size_t n = bytes / 2;
  if (n == 0 || n > PCM_BYTES / 2) return;

  memcpy(gIn, gHist, sizeof(gHist));
  memcpy(gIn + FIR_TAPS, pcm, n * 2);

  const size_t cap = SALIDA_BYTES / 4;             // 4 bytes por trama
  while ((gRsP2 >> 1) + FIR_POST < (int)n) {
    const int ci = FIR_TAPS + (gRsP2 >> 1);
    const float *c = gCoef[gRsP2 & 1];
    const int16_t *x = &gIn[ci - FIR_PRE];
    float acc = 0;
    for (int t = 0; t < FIR_TAPS; t++) acc += c[t] * (float)x[t];
    int v = (int)lrintf(acc);
    if (v > 32767) v = 32767; else if (v < -32768) v = -32768;

    if (gSalidaTramas < cap) {
      gSalida[2 * gSalidaTramas]     = (int16_t)v;
      gSalida[2 * gSalidaTramas + 1] = (int16_t)v;
      gSalidaTramas++;
    } else {
      gSalidaDescartadas++;
    }
    gRsP2 += 3;                                    // 1,5 muestras de entrada
  }
  gRsP2 -= 2 * (int)n;
  memcpy(gHist, gIn + n, sizeof(gHist));           // ultimas FIR_TAPS muestras

  // Streaming: empezar (o reanudar tras un corte) al reunir el colchon.
  if (!gPlay && gPrebufMs > 0 &&
      (gSalidaTramas - gSalidaPos) >= (size_t)gPrebufMs * RATE_BUS / 1000)
    gPlay = true;
}

// Descarta lo que el microfono haya capturado mientras sonaba el altavoz.
static void flushRx() {
  size_t r;
  int guard = 64;
  do {
    r = 0;
    i2s_channel_read(rxH, gEstereo, sizeof(gEstereo), &r, 0);
  } while (r > 0 && --guard);
  gAcc = 0;
}

// Ajusta el colchon al cerrar turno: crece si hubo cortes, baja 100 ms si no.
static void ajustarColchon() {
  if (PREBUFFER_MS <= 0) return;
  const uint32_t minimo = (uint32_t)PREBUFFER_MS, maximo = (uint32_t)PREBUFFER_MAX_MS;
  if (gUnderruns > 0) {
    uint32_t nuevo = gPrebufMs + 500;
    if (gUltRatio > 0 && gUltRatio < 1.0f) {       // llegada mas lenta que el habla: lo que falta
      const uint32_t falta = (uint32_t)((1.0f - gUltRatio) * (float)gUltDurMs * 1.15f);
      if (falta > nuevo) nuevo = falta;
    }
    gPrebufMs = (nuevo > maximo) ? maximo : nuevo;
  } else if (gPrebufMs > minimo) {
    gPrebufMs = (gPrebufMs - 100 < minimo) ? minimo : gPrebufMs - 100;
  }
}

// Reproduce desde PSRAM en bloques; el DMA marca el ritmo real y entre bloques
// se atiende el WebSocket.
static void drainAudio() {
  if (!gPlay) return;
  if (!gReproducir || !gSalida) {                  // reproduccion desactivada: descartar
    resetAudio();
    return;
  }

  const size_t bloque = 800;                       // 50 ms a 16 kHz
  while (gSalidaPos < gSalidaTramas) {
    size_t n = gSalidaTramas - gSalidaPos;
    if (n > bloque) n = bloque;

    size_t escrito = 0;
    const esp_err_t err =
        i2s_channel_write(txH, &gSalida[gSalidaPos * 2], n * 4, &escrito, 500);
    gSalidaPos += escrito / 4;
    if (err != ESP_OK && escrito == 0) return;     // se reintenta en la proxima vuelta
    ws.loop();                                     // puede llegar mas audio o un "interrupted"
  }

  if (gTurnoCompleto) {                            // fin del turno
    ajustarColchon();
    Serial.printf("[play] fin  underruns %u  descartadas %u  colchon %u ms\n",
                  (unsigned)gUnderruns, (unsigned)gSalidaDescartadas, (unsigned)gPrebufMs);
    resetAudio();
    muteUntil = millis() + DMA_TAIL_MS + MUTE_MS;  // la cola del DMA aun suena
    flushRx();
  } else {                                         // se vacio antes de tiempo
    gPlay = false;                                 // esperar al colchon otra vez
    gUnderruns++;
  }
}

// --- WebSocket ------------------------------------------------------------

// Quita escapes JSON (\/ , \uXXXX ...) dentro del base64, en el sitio.
static size_t unescapeInPlace(uint8_t *s, size_t len) {
  size_t w = 0;
  for (size_t r = 0; r < len; r++) {
    if (s[r] != '\\' || r + 1 >= len) { s[w++] = s[r]; continue; }
    const uint8_t c = s[++r];
    if (c == 'u' && r + 4 < len) {
      const char h[5] = {(char)s[r + 1], (char)s[r + 2], (char)s[r + 3], (char)s[r + 4], 0};
      s[w++] = (uint8_t)strtoul(h, nullptr, 16);
      r += 4;
    } else {
      s[w++] = c;
    }
  }
  return w;
}

static void imprimirTurno() {
  if (gRxMuestras == 0) return;
  const float dur = (float)gRxMuestras / (float)RATE_API;               // s de audio
  const float llegada = (float)(gTLast - gT0) / 1000.0f;                // s entre 1er y ultimo trozo
  const float resto = (float)(gRxMuestras - gPrimerTrozo) / (float)RATE_API;
  gUltDurMs = (uint32_t)(dur * 1000.0f);
  gUltRatio = (llegada > 0.05f) ? resto / llegada : 0;
  Serial.printf("[turno] audio %.1f s | llego en %.1f s", dur, llegada);
  if (llegada > 0.05f) Serial.printf(" (%.2fx tiempo real)", resto / llegada);
  Serial.printf(" | hueco max %u ms\n", (unsigned)gMaxGap);
}

static void onAudio(const uint8_t *pcm, size_t bytes) {
  const uint32_t ahora = millis();
  const size_t n = bytes / 2;
  if (gT0 == 0) {
    gT0 = ahora;
    gPrimerTrozo = n;
  } else {
    const uint32_t gap = ahora - gTLast;
    if (gap > gMaxGap) gMaxGap = gap;
  }
  gTLast = ahora;
  gRxMuestras += n;
#if DEBUG_AUDIO
  Serial.printf("[audio] %u muestras  t=%lu ms\n", (unsigned)n, (unsigned long)ahora);
#endif
  if (gReproducir) playPcm(pcm, bytes);
}

static void onMessage(uint8_t *p, size_t n) {
  const bool esAudio = (memmem(p, n, "inlineData", 10) != nullptr);

  // Volcado crudo solo ANTES de sesion: ahi llegan los errores del servidor
  // (modelo o clave rechazados). Ya en sesion serian decenas de {} por turno.
  if (!sessionReady) {
    const size_t m = n > 300 ? 300 : n;
    Serial.printf("[WS rx %u] ", (unsigned)n);
    for (size_t i = 0; i < m; i++) {
      const char c = (char)p[i];
      Serial.print((c >= 32 && c < 127) ? c : '.');
    }
    Serial.println();
  }

  // Banderas (se calculan ANTES de tocar el contenido del mensaje).
  const bool setupOk    = memmem(p, n, "setupComplete", 13) != nullptr;
  const bool interrumpe = memmem(p, n, "\"interrupted\"", 13) != nullptr;
  const bool completo   = memmem(p, n, "\"turnComplete\"", 14) != nullptr;

  if (setupOk) {
    sessionReady = true;
    Serial.println(F("[Sesion lista] Habla con Gemini"));
  }

  if (interrumpe) {                                // el servidor corta su respuesta
    if (gPlay) muteUntil = millis() + DMA_TAIL_MS + 200;   // aun suena la cola del DMA
    resetAudio();
    Serial.println(F("[interrupted] respuesta descartada"));
  }

  // Audio: "data":"<base64>" se localiza y decodifica directamente.
  if (esAudio) {
    const uint8_t *end = p + n;
    uint8_t *d = (uint8_t *)memmem(p, n, "\"data\"", 6);
    if (d) {
      d += 6;
      while (d < end && *d != '"') d++;            // salta ':' y espacios
      if (d < end) d++;                            // comilla de apertura
      uint8_t *e = (d < end) ? (uint8_t *)memchr(d, '"', (size_t)(end - d)) : nullptr;
      if (e) {
        size_t blen = (size_t)(e - d);
        if (memchr(d, '\\', blen)) blen = unescapeInPlace(d, blen);
        size_t len = 0;
        const int rc = mbedtls_base64_decode(gPcm, sizeof(gPcm), &len, d, blen);
        if (rc == 0 && len > 1) {
          onAudio(gPcm, len);
        } else {
          Serial.printf("[audio] base64 fallo rc=%d (b64 %u B, buffer %u B)\n",
                        rc, (unsigned)blen, (unsigned)sizeof(gPcm));
        }
      } else {
        Serial.println(F("[audio] no se encontro el cierre de \"data\""));
      }
    }
  }

  if (completo) {
    imprimirTurno();
    gT0 = gTLast = gMaxGap = 0; gRxMuestras = gPrimerTrozo = 0;
    gTurnoCompleto = true;
    gPlay = true;                                  // reproducir lo acumulado
  }
}

static void onWs(WStype_t type, uint8_t *payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED:
      Serial.println(F("[WS] conectado, enviando setup"));
      ws.sendTXT(SETUP);
      break;
    case WStype_DISCONNECTED:
      sessionReady = false;
      resetAudio();
      Serial.println(F("[WS] desconectado"));
      break;
    case WStype_ERROR:
      Serial.println(F("[WS] ERROR de protocolo"));
      break;
    case WStype_TEXT:
    case WStype_BIN:
      onMessage(payload, length);
      break;
    default:
      break;
  }
}

// --- Microfono -------------------------------------------------------------
static uint32_t gMsgEnviados = 0;   // contadores de diagnostico
static uint32_t gBytesEnviados = 0;
static int      gRmsL = 0, gRmsR = 0;   // energia por canal
static int      gCanal = 0;             // 0 = izquierdo, 1 = derecho
static bool     gMicActivo = true;      // 'p' lo activa/desactiva (pruebas)

static void streamMic() {
#if !SIN_MIC
  // Lectura corta (5 ms) acumulando el bloque: el bucle vuelve a ws.loop() a
  // menudo en vez de esperar 32 ms a tener 512 tramas.
  size_t leidos = 0;
  i2s_channel_read(rxH, (uint8_t *)gEstereo + gAcc, sizeof(gEstereo) - gAcc, &leidos, 5);
  gAcc += leidos;
  if (gAcc < sizeof(gEstereo)) return;
  gAcc = 0;

  const size_t frames = CHUNK;               // estereo 16 bits: 512 tramas

  // Energia de cada canal (el ES7210 entrega los dos microfonos separados).
  int64_t sL = 0, sR = 0;
  for (size_t i = 0; i < frames; i++) {
    const int32_t l = gEstereo[i * 2], r = gEstereo[i * 2 + 1];
    sL += l * l;
    sR += r * r;
  }
  gRmsL = (int)sqrtf((float)(sL / (int64_t)frames));
  gRmsR = (int)sqrtf((float)(sR / (int64_t)frames));

  // Canal estable: energia suavizada y cambio solo con ventaja clara (histeresis).
  static float eL = 0, eR = 0;
  eL += 0.1f * ((float)gRmsL - eL);
  eR += 0.1f * ((float)gRmsR - eR);
  if (gCanal == 0 && eR > eL * 2.0f + 50.0f) gCanal = 1;
  else if (gCanal == 1 && eL > eR * 2.0f + 50.0f) gCanal = 0;

  for (size_t i = 0; i < frames; i++) gMono[i] = gEstereo[i * 2 + gCanal];

  if (!gMicActivo) return;
  // Silencio mientras Gemini habla, hay audio pendiente o suena la cola del DMA.
  if (!sessionReady || millis() < muteUntil || gPlay || gSalidaTramas > 0) return;

  size_t off = sizeof(PREFIX) - 1;
  memcpy(gMsg, PREFIX, off);

  size_t code = 0;
  if (mbedtls_base64_encode((uint8_t *)gMsg + off, sizeof(gMsg) - off - sizeof(SUFFIX),
                            &code, (const uint8_t *)gMono,
                            frames * sizeof(int16_t)) != 0) return;
  off += code;
  memcpy(gMsg + off, SUFFIX, sizeof(SUFFIX));

  const size_t total = off + sizeof(SUFFIX) - 1;
  if (ws.sendTXT(gMsg, total)) {
    gMsgEnviados++;
    gBytesEnviados += total;
  }
#endif
}

#if DEBUG_CMDS
#include "debug.h"          // tono, turno de texto y comandos 'p'/'a'
#endif

// =========================================================================
void setup() {
  Serial.begin(115200);
  // CRITICO: sin monitor abierto el buffer USB-CDC se llena y cada print espera
  // hasta ~2 s (20 x 100 ms), congelando el bucle. Con timeout 0 descarta y
  // devuelve el control, asi el equipo funciona sin monitor.
  Serial.setTxTimeoutMs(0);
  delay(400);
  Serial.println(F("\n=== Atlas v3 (ES8311 + ES7210) ==="));
  Serial.printf("[cfg] DEBUG_CMDS=%d SIN_MIC=%d PREBUFFER_MS=%d VAD=%d (%d ms) MUTE_MS=%u\n",
                (int)DEBUG_CMDS, (int)SIN_MIC, (int)PREBUFFER_MS, (int)AJUSTAR_VAD,
                (int)VAD_SILENCE_MS, (unsigned)MUTE_MS);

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

  // Buffer de reproduccion en PSRAM: 1 MB = 16 s de audio a 16 kHz.
  gSalida = (int16_t *)ps_malloc(SALIDA_BYTES);
  if (!gSalida) {
    Serial.println(F("ERROR: sin PSRAM para el buffer de audio."));
    Serial.println(F("       Revisa que PSRAM este en 'OPI PSRAM'."));
    while (true) delay(1000);
  }
  Serial.printf("[psram] buffer de salida %u KB, libre %u KB\n",
                (unsigned)(SALIDA_BYTES / 1024),
                (unsigned)(ESP.getFreePsram() / 1024));

  rsInit();

  if (!i2sStart()) {
    Serial.println(F("ERROR: no se pudo iniciar I2S"));
    while (true) delay(1000);
  }
  es8311Init();
  es7210Init();
  Serial.println(F("[audio] codecs listos a 16 kHz"));

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);                      // sin ahorro de energia: menos latencia
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print(F("[WiFi]"));
  for (uint32_t t = millis(); WiFi.status() != WL_CONNECTED && millis() - t < 25000;) {
    delay(500);
    Serial.print('.');
  }
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println(F("\nERROR: sin WiFi"));
    while (true) delay(1000);
  }
  WiFi.setSleep(false);                      // se reafirma ya conectado
  Serial.printf("\n[WiFi] IP %s  RSSI %d dBm\n",
                WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
  if (WiFi.RSSI() < -70)
    Serial.println(F("[WiFi] AVISO: senal debil (< -70 dBm), acerca el equipo al router."));

  ws.beginSSL(String(HOST), 443, String(PATH) + GEMINI_API_KEY, "", "");
  ws.onEvent(onWs);
  ws.setReconnectInterval(5000);
  ws.enableHeartbeat(15000, 3000, 2);
}

void loop() {
  ws.loop();
  streamMic();
  drainAudio();

#if DEBUG_CMDS
  debugComandos();                                  // 'h' 't' 'p' 'a'
#endif

  // Estado una vez por segundo (solo si hay monitor, para no gastar CPU).
  static uint32_t ultimo = 0;
  static uint32_t prevMsg = 0, prevBytes = 0;
  const uint32_t ahora = millis();
  if (ahora - ultimo >= 1000) {
    ultimo = ahora;
    if (Serial) {
      Serial.printf("[mic] L %d R %d  usa %s  %u msg/s  %u B/s  sesion %s  buf %u  rssi %d\n",
                    gRmsL, gRmsR, gCanal ? "R" : "L",
                    (unsigned)(gMsgEnviados - prevMsg),
                    (unsigned)(gBytesEnviados - prevBytes),
                    sessionReady ? "si" : "no",
                    (unsigned)gSalidaTramas,
                    (int)WiFi.RSSI());
    }
    prevMsg = gMsgEnviados;
    prevBytes = gBytesEnviados;
  }
}
