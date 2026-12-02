/*
 * ============================================================================
 *  AudioTest — prueba de energia, I2C y sonido del modulo LAFVIN
 * ============================================================================
 *
 *  Hace tres cosas, en este orden:
 *    1. Escanea el bus I2C y confirma que el ES8311 (0x18) y el ES7210 (0x41)
 *       responden  ->  eso prueba que el modulo RECIBE ENERGIA.
 *    2. Inicializa el ES8311 por I2C (secuencia de registros del driver de
 *       Espressif) y arranca I2S a 16 kHz.
 *    3. Reproduce un tono de 440 Hz SOLO cuando se lo pides por el monitor.
 *
 *  ARRANCA EN SILENCIO. Para oir el tono, escribe una tecla y pulsa Enter.
 *
 * ----------------------------------------------------------------------------
 *  COMANDOS POR EL MONITOR SERIE (115200)
 * ----------------------------------------------------------------------------
 *    t  ->  3 segundos de tono de 440 Hz
 *    l  ->  tono continuo (hasta que pulses s)
 *    s  ->  silencio
 *    +  ->  subir volumen
 *    -  ->  bajar volumen
 *    m  ->  silenciar el DAC a nivel de chip (mas silencioso que "s")
 *    u  ->  desilenciar
 *    ?  ->  mostrar esta ayuda
 *
 *  Ojo: "s" deja el I2S enviando ceros; "m" ademas pone el volumen del chip
 *  a 0, lo que elimina cualquier siseo residual.
 *
 * ----------------------------------------------------------------------------
 *  PINES (segun docs/pinout.md y la doc oficial de LAFVIN)
 * ----------------------------------------------------------------------------
 *    SDA  -> GPIO1      SCL  -> GPIO2
 *    MCLK -> GPIO38     BCLK -> GPIO14     WS -> GPIO13
 *    DIN  -> GPIO12     DOUT -> GPIO45     PA_EN -> GPIO48
 *    5V   -> 5V         GND  -> GND
 *
 *  Configuracion del IDE: ESP32S3 Dev Module, USB CDC On Boot: Enabled.
 *  Partition Scheme: Custom o Huge APP (incluye partitions.csv).
 * ============================================================================
 */

#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include <string.h>
#include "driver/i2s_std.h"

// ------------------------------------------------------------------ pines
static const int PIN_SDA   = 1;
static const int PIN_SCL   = 2;
static const int PIN_MCLK  = 38;
static const int PIN_BCLK  = 14;
static const int PIN_WS    = 13;
static const int PIN_DOUT  = 45;
static const int PIN_PA_EN = 48;

// ------------------------------------------------------------- parametros
static const uint8_t  ES8311_ADDR = 0x18;
static const uint8_t  ES7210_ADDR = 0x41;
static const uint8_t  REG_DAC_VOL = 0x32;

static const uint32_t SAMPLE_RATE = 16000;
static const float    TONE_HZ     = 440.0f;
static const int16_t  AMPLITUDE   = 8000;

static const int kFrames = 256;                 // 16 ms a 16 kHz
static int16_t   gBuf[kFrames * 2];             // estereo entrelazado
static float     gPhase = 0.0f;

static i2s_chan_handle_t txChan = nullptr;
static uint8_t  gVolume  = 0xC0;                // ~75 %
static bool     gMuted   = false;

// ------------------------------------------------------------- I2C codec
static bool esWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(ES8311_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

static int esRead(uint8_t reg) {
  Wire.beginTransmission(ES8311_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(ES8311_ADDR, (uint8_t)1) != 1) return -1;
  return Wire.available() ? Wire.read() : -1;
}

static void scanI2C() {
  int n = 0;
  Serial.println(F("  Direccion | Estado"));
  Serial.println(F("  ----------|-----------------------------"));
  for (uint8_t a = 0x01; a < 0x80; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() != 0) continue;
    n++;
    const char *who = "";
    if (a == ES8311_ADDR)      who = "  <- ES8311 (DAC / altavoz)";
    else if (a == ES7210_ADDR) who = "  <- ES7210 (ADC / microfonos)";
    Serial.printf("    0x%02X   | responde%s\n", a, who);
  }
  if (n == 0) {
    Serial.println(F("     ninguna  | NADIE responde"));
    Serial.println(F("\n  El modulo no esta alimentado o SDA/SCL no hacen contacto."));
    Serial.println(F("  Revisa 5V, GND y que los cables esten en GPIO1 y GPIO2."));
  } else {
    Serial.printf("  %d dispositivo(s) en el bus.\n", n);
  }
}

/*
 * Secuencia de inicializacion del ES8311, extraida del driver de Espressif
 * (esp_codec_dev / ES8311.h). Valores para MCLK = 4,096 MHz y fs = 16 kHz
 * (coeficiente {4096000, 16000} de la tabla del fabricante).
 *
 * Modo: SLAVE (el ESP32 genera MCLK/BCLK/LRCK) y solo DAC (reproduccion).
 */
static bool es8311Init() {
  bool ok = true;

  ok &= esWrite(0x01, 0x30);
  ok &= esWrite(0x02, 0x00);
  ok &= esWrite(0x03, 0x10);
  ok &= esWrite(0x16, 0x24);   // ganancia del ADC
  ok &= esWrite(0x04, 0x10);
  ok &= esWrite(0x05, 0x00);
  ok &= esWrite(0x0B, 0x00);
  ok &= esWrite(0x0C, 0x00);
  ok &= esWrite(0x10, 0x1F);
  ok &= esWrite(0x11, 0x7F);
  ok &= esWrite(0x00, 0x80);   // reset
  delay(20);

  int r = esRead(0x00);
  if (r < 0) return false;
  ok &= esWrite(0x00, (uint8_t)(r & 0xBF));   // SLAVE

  ok &= esWrite(0x01, 0x3F);

  r = esRead(0x01);
  if (r < 0) return false;
  ok &= esWrite(0x01, (uint8_t)(r & 0x7F));   // MCLK desde el pin

  ok &= esWrite(0x02, 0x00);
  ok &= esWrite(0x05, 0x00);
  ok &= esWrite(0x03, 0x10);
  ok &= esWrite(0x04, 0x10);
  ok &= esWrite(0x07, 0x00);
  ok &= esWrite(0x08, 0xFF);
  ok &= esWrite(0x06, 0x03);

  r = esRead(0x01); if (r >= 0) esWrite(0x01, (uint8_t)(r & ~0x40));
  r = esRead(0x06); if (r >= 0) esWrite(0x06, (uint8_t)(r & ~0x20));

  ok &= esWrite(0x13, 0x10);
  ok &= esWrite(0x1B, 0x0A);
  ok &= esWrite(0x1C, 0x6A);

  // I2S, 16 bits
  r = esRead(0x09); if (r >= 0) esWrite(0x09, (uint8_t)(r | 0x0C));
  r = esRead(0x0A); if (r >= 0) esWrite(0x0A, (uint8_t)(r | 0x0C));
  r = esRead(0x09); if (r >= 0) esWrite(0x09, (uint8_t)(r & 0xFC));
  r = esRead(0x0A); if (r >= 0) esWrite(0x0A, (uint8_t)(r & 0xFC));

  // arranque en modo DECODE (solo DAC)
  r = esRead(0x09); if (r >= 0) esWrite(0x09, (uint8_t)(r & 0xBF));
  r = esRead(0x0A); if (r >= 0) esWrite(0x0A, (uint8_t)((r & 0xBF) | 0x40));

  ok &= esWrite(0x17, 0xBF);
  ok &= esWrite(0x0E, 0x02);
  ok &= esWrite(0x12, 0x00);
  ok &= esWrite(0x14, 0x1A);
  r = esRead(0x14); if (r >= 0) esWrite(0x14, (uint8_t)(r & ~0x40));
  ok &= esWrite(0x0D, 0x01);
  ok &= esWrite(0x15, 0x40);
  ok &= esWrite(0x37, 0x48);
  ok &= esWrite(0x45, 0x00);

  ok &= esWrite(REG_DAC_VOL, gVolume);
  return ok;
}

// ------------------------------------------------------------------- I2S
static bool i2sStart() {
  i2s_chan_config_t chanCfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  if (i2s_new_channel(&chanCfg, &txChan, nullptr) != ESP_OK) return false;

  i2s_std_config_t cfg = {};
  cfg.clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE);
  cfg.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,
                                                     I2S_SLOT_MODE_STEREO);
  cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;   // 4,096 MHz
  cfg.gpio_cfg.mclk = (gpio_num_t)PIN_MCLK;
  cfg.gpio_cfg.bclk = (gpio_num_t)PIN_BCLK;
  cfg.gpio_cfg.ws   = (gpio_num_t)PIN_WS;
  cfg.gpio_cfg.dout = (gpio_num_t)PIN_DOUT;
  cfg.gpio_cfg.din  = I2S_GPIO_UNUSED;

  if (i2s_channel_init_std_mode(txChan, &cfg) != ESP_OK) return false;
  return i2s_channel_enable(txChan) == ESP_OK;
}

// --------------------------------------------------------------- audio out
static int blocksForMs(uint32_t ms) {
  return (int)(((uint64_t)SAMPLE_RATE * ms) / 1000ULL / (uint64_t)kFrames);
}

static void writeBlock() {
  size_t written = 0;
  i2s_channel_write(txChan, gBuf, sizeof(gBuf), &written, 1000);
}

static void playSilenceMs(uint32_t ms) {
  memset(gBuf, 0, sizeof(gBuf));
  const int blocks = blocksForMs(ms);
  for (int b = 0; b < blocks; b++) writeBlock();
}

static void playToneMs(uint32_t ms) {
  const int blocks = blocksForMs(ms);
  for (int b = 0; b < blocks; b++) {
    for (int i = 0; i < kFrames; i++) {
      const int16_t s = (int16_t)(AMPLITUDE * sinf(gPhase));
      gPhase += 2.0f * (float)PI * TONE_HZ / (float)SAMPLE_RATE;
      if (gPhase > 2.0f * (float)PI) gPhase -= 2.0f * (float)PI;
      gBuf[2 * i]     = s;
      gBuf[2 * i + 1] = s;
    }
    writeBlock();
  }
}

static void setVolume(uint8_t v) {
  gVolume = v;
  if (!gMuted) esWrite(REG_DAC_VOL, gVolume);
  Serial.printf("    Volumen: %u (0-255)\n", gVolume);
}

static void printHelp() {
  Serial.println(F("\n  Comandos:"));
  Serial.println(F("    t  tono 3 s        l  tono continuo (hasta 's')"));
  Serial.println(F("    s  silencio        m  silenciar chip     u  desilenciar"));
  Serial.println(F("    +  subir volumen   -  bajar volumen      ?  esta ayuda"));
}

// ------------------------------------------------------------------ setup
void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println();
  Serial.println(F("=================================================="));
  Serial.println(F(" AudioTest - modulo LAFVIN (ES8311 + ES7210)"));
  Serial.println(F("=================================================="));

  pinMode(PIN_PA_EN, OUTPUT);
  digitalWrite(PIN_PA_EN, HIGH);

  Serial.println(F("\n[1] Escaneo del bus I2C (SDA=1, SCL=2)"));
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(100000);
  Wire.setTimeOut(50);
  delay(20);
  scanI2C();

  Serial.println(F("\n[2] Inicializando ES8311"));
  Wire.beginTransmission(ES8311_ADDR);
  if (Wire.endTransmission() != 0) {
    Serial.println(F("    El ES8311 no responde en 0x18: no puedo seguir."));
    return;
  }

  if (!i2sStart()) {
    Serial.println(F("    ERROR: no se pudo arrancar el I2S."));
    return;
  }
  Serial.printf("    I2S OK: MCLK=%d BCLK=%d WS=%d DOUT=%d @ %lu Hz\n",
                PIN_MCLK, PIN_BCLK, PIN_WS, PIN_DOUT, (unsigned long)SAMPLE_RATE);

  if (!es8311Init()) {
    Serial.println(F("    AVISO: alguna escritura I2C fallo; sigo igual."));
  }
  Serial.printf("    ES8311 configurado. ID 0xFD=0x%02X 0xFE=0x%02X\n",
                esRead(0xFD) & 0xFF, esRead(0xFE) & 0xFF);

  // Arranca en silencio: dos bloques de ceros para dejar el DAC estable.
  playSilenceMs(100);
  Serial.println(F("\n[3] En SILENCIO. Nada suena hasta que lo pidas."));
  printHelp();
  Serial.print(F("\n  > "));
}

// ------------------------------------------------------------------- loop
void loop() {
  if (!Serial.available()) {
    // Sin ordenes: se mantiene en silencio, alimentando ceros al I2S.
    playSilenceMs(100);
    return;
  }

  const int c = Serial.read();
  if (c == '\r' || c == '\n') return;
  Serial.printf("%c\n", c);

  switch (c) {
    case 't':
      Serial.println(F("    Tono 3 s..."));
      playToneMs(3000);
      playSilenceMs(200);
      Serial.println(F("    Fin."));
      break;

    case 'l':
      Serial.println(F("    Tono continuo. Pulsa 's' para parar."));
      while (true) {
        playToneMs(100);
        if (Serial.available()) {
          const int k = Serial.read();
          if (k == 's' || k == 'S') { Serial.println(F("    Parado.")); break; }
        }
      }
      playSilenceMs(200);
      break;

    case 's':
      playSilenceMs(300);
      Serial.println(F("    Silencio."));
      break;

    case 'm':
      gMuted = true;
      esWrite(REG_DAC_VOL, 0x00);
      playSilenceMs(200);
      Serial.println(F("    Chip silenciado (volumen 0)."));
      break;

    case 'u':
      gMuted = false;
      esWrite(REG_DAC_VOL, gVolume);
      Serial.printf("    Chip activo, volumen %u.\n", gVolume);
      break;

    case '+':
      setVolume(gVolume < 240 ? (uint8_t)(gVolume + 16) : 255);
      break;

    case '-':
      setVolume(gVolume > 16 ? (uint8_t)(gVolume - 16) : 0);
      break;

    case '?':
      printHelp();
      break;

    default:
      Serial.println(F("    Comando no reconocido. Pulsa '?'."));
      break;
  }
  Serial.print(F("  > "));
}
