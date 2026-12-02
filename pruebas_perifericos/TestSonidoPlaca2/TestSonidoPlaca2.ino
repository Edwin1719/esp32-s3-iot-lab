/*
 * ============================================================================
 *  TestSonidoPlaca2 — audio configurable para la placa 2
 * ============================================================================
 *
 *  A diferencia de AudioTest/MicTest, los pines NO estan fijos en el codigo:
 *  se declaran arriba y se pueden cambiar sin tocar la logica.
 *
 *  DIAGNOSTICO EN 4 PASOS
 *    1. Niveles en reposo de SDA/SCL -> detecta pull-ups externos.
 *       Si el modulo esta alimentado, sus pull-ups mantienen las lineas en
 *       ALTO. Si esta sin alimentar, quedan flotando o en bajo.
 *    2. Escaneo I2C de las direcciones tipicas de codec.
 *    3. Si aparece el ES8311 (0x18) -> inicializa y reproduce un tono.
 *    4. Si aparece el ES7210 (0x41) -> inicializa y muestra nivel de micro.
 *
 *  Monitor Serie a 115200.
 * ============================================================================
 */

#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include "driver/i2s_std.h"

// ================== CONFIGURACION DE PINES (cambiar solo aqui) ==============
static const int PIN_SDA  = 1;
static const int PIN_SCL  = 2;
static const int PIN_MCLK = 38;
static const int PIN_BCLK = 14;
static const int PIN_WS   = 13;
static const int PIN_DIN  = 12;
static const int PIN_DOUT = 45;
static const int PIN_PA   = 48;
// ============================================================================

static const uint8_t ES8311_ADDR = 0x18;
static const uint8_t ES7210_ADDR = 0x41;
static const uint32_t SAMPLE_RATE = 16000;

static i2s_chan_handle_t txChan = nullptr;
static i2s_chan_handle_t rxChan = nullptr;
static int16_t gBuf[512];

// ---------------------------------------------------------------- utilidades
static bool esWrite(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

static int esRead(uint8_t addr, uint8_t reg) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(addr, (uint8_t)1) != 1) return -1;
  return Wire.available() ? Wire.read() : -1;
}

// ------------------------------------------------- paso 1: lineas en reposo
static void checkIdleLevels() {
  Serial.println(F("\n[1] Niveles en reposo de SDA/SCL (sin pull-up interno)"));
  pinMode(PIN_SDA, INPUT);
  pinMode(PIN_SCL, INPUT);
  delay(20);
  const int sda = digitalRead(PIN_SDA);
  const int scl = digitalRead(PIN_SCL);
  Serial.printf("    SDA=%d  SCL=%d\n", sda, scl);

  if (sda == HIGH && scl == HIGH) {
    Serial.println(F("    AMBAS EN ALTO: hay pull-ups externos."));
    Serial.println(F("    Senal de que el modulo esta alimentado. Buen indicio."));
  } else {
    Serial.println(F("    Alguna linea NO esta en alto."));
    Serial.println(F("    Lo normal si el modulo esta SIN alimentar o desconectado."));
    Serial.println(F("    Revisa 5V y GND en el modulo antes de seguir."));
  }
}

// --------------------------------------------------------- paso 2: escaneo
static void scanCodecAddresses() {
  Serial.println(F("\n[2] Escaneo I2C en los pines configurados"));
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(100000);
  Wire.setTimeOut(50);
  delay(20);

  bool any = false;
  const uint8_t addr[] = {0x18, 0x40, 0x41, 0x34, 0x51};
  for (uint8_t a : addr) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      const char *who = (a == 0x18) ? "ES8311 (salida)"
                      : (a == 0x41) ? "ES7210 (microfonos)"
                      : "desconocido";
      Serial.printf("    ACK en 0x%02X  -> %s\n", a, who);
      any = true;
    }
  }
  if (!any) {
    Serial.println(F("    Sin ACK en ninguna direccion de codec."));
  }

  // Escaneo completo, por si el chip usa otra direccion
  Serial.println(F("    Barrido completo 0x08..0x77:"));
  int n = 0;
  for (uint8_t a = 0x08; a <= 0x77; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { Serial.printf("      0x%02X\n", a); n++; }
  }
  if (n == 0) Serial.println(F("      ninguno"));
}

// -------------------------------------------------- paso 3: salida (ES8311)
static bool i2sStartTx() {
  i2s_chan_config_t chanCfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  if (i2s_new_channel(&chanCfg, &txChan, nullptr) != ESP_OK) return false;

  i2s_std_config_t cfg = {};
  cfg.clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE);
  cfg.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,
                                                     I2S_SLOT_MODE_STEREO);
  cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
  cfg.gpio_cfg.mclk = (gpio_num_t)PIN_MCLK;
  cfg.gpio_cfg.bclk = (gpio_num_t)PIN_BCLK;
  cfg.gpio_cfg.ws   = (gpio_num_t)PIN_WS;
  cfg.gpio_cfg.dout = (gpio_num_t)PIN_DOUT;
  cfg.gpio_cfg.din  = I2S_GPIO_UNUSED;

  if (i2s_channel_init_std_mode(txChan, &cfg) != ESP_OK) return false;
  return i2s_channel_enable(txChan) == ESP_OK;
}

static bool es8311Init() {
  bool ok = true;
  ok &= esWrite(ES8311_ADDR, 0x01, 0x30);
  ok &= esWrite(ES8311_ADDR, 0x02, 0x00);
  ok &= esWrite(ES8311_ADDR, 0x03, 0x10);
  ok &= esWrite(ES8311_ADDR, 0x16, 0x24);
  ok &= esWrite(ES8311_ADDR, 0x04, 0x10);
  ok &= esWrite(ES8311_ADDR, 0x05, 0x00);
  ok &= esWrite(ES8311_ADDR, 0x0B, 0x00);
  ok &= esWrite(ES8311_ADDR, 0x0C, 0x00);
  ok &= esWrite(ES8311_ADDR, 0x10, 0x1F);
  ok &= esWrite(ES8311_ADDR, 0x11, 0x7F);
  ok &= esWrite(ES8311_ADDR, 0x00, 0x80);
  delay(20);

  int r = esRead(ES8311_ADDR, 0x00);
  if (r < 0) return false;
  ok &= esWrite(ES8311_ADDR, 0x00, (uint8_t)(r & 0xBF));
  ok &= esWrite(ES8311_ADDR, 0x01, 0x3F);
  r = esRead(ES8311_ADDR, 0x01);
  if (r < 0) return false;
  ok &= esWrite(ES8311_ADDR, 0x01, (uint8_t)(r & 0x7F));

  ok &= esWrite(ES8311_ADDR, 0x02, 0x00);
  ok &= esWrite(ES8311_ADDR, 0x05, 0x00);
  ok &= esWrite(ES8311_ADDR, 0x03, 0x10);
  ok &= esWrite(ES8311_ADDR, 0x04, 0x10);
  ok &= esWrite(ES8311_ADDR, 0x07, 0x00);
  ok &= esWrite(ES8311_ADDR, 0x08, 0xFF);
  ok &= esWrite(ES8311_ADDR, 0x06, 0x03);

  r = esRead(ES8311_ADDR, 0x01); if (r >= 0) esWrite(ES8311_ADDR, 0x01, (uint8_t)(r & ~0x40));
  r = esRead(ES8311_ADDR, 0x06); if (r >= 0) esWrite(ES8311_ADDR, 0x06, (uint8_t)(r & ~0x20));

  ok &= esWrite(ES8311_ADDR, 0x13, 0x10);
  ok &= esWrite(ES8311_ADDR, 0x1B, 0x0A);
  ok &= esWrite(ES8311_ADDR, 0x1C, 0x6A);

  r = esRead(ES8311_ADDR, 0x09); if (r >= 0) esWrite(ES8311_ADDR, 0x09, (uint8_t)(r | 0x0C));
  r = esRead(ES8311_ADDR, 0x0A); if (r >= 0) esWrite(ES8311_ADDR, 0x0A, (uint8_t)(r | 0x0C));
  r = esRead(ES8311_ADDR, 0x09); if (r >= 0) esWrite(ES8311_ADDR, 0x09, (uint8_t)(r & 0xFC));
  r = esRead(ES8311_ADDR, 0x0A); if (r >= 0) esWrite(ES8311_ADDR, 0x0A, (uint8_t)(r & 0xFC));

  r = esRead(ES8311_ADDR, 0x09); if (r >= 0) esWrite(ES8311_ADDR, 0x09, (uint8_t)(r & 0xBF));
  r = esRead(ES8311_ADDR, 0x0A); if (r >= 0) esWrite(ES8311_ADDR, 0x0A, (uint8_t)((r & 0xBF) | 0x40));

  ok &= esWrite(ES8311_ADDR, 0x17, 0xBF);
  ok &= esWrite(ES8311_ADDR, 0x0E, 0x02);
  ok &= esWrite(ES8311_ADDR, 0x12, 0x00);
  ok &= esWrite(ES8311_ADDR, 0x14, 0x1A);
  r = esRead(ES8311_ADDR, 0x14); if (r >= 0) esWrite(ES8311_ADDR, 0x14, (uint8_t)(r & ~0x40));
  ok &= esWrite(ES8311_ADDR, 0x0D, 0x01);
  ok &= esWrite(ES8311_ADDR, 0x15, 0x40);
  ok &= esWrite(ES8311_ADDR, 0x37, 0x48);
  ok &= esWrite(ES8311_ADDR, 0x45, 0x00);
  ok &= esWrite(ES8311_ADDR, 0x32, 0xC0);
  return ok;
}

static void playTone(int ms) {
  float phase = 0.0f;
  const int frames = 256;
  const int blocks = ms * SAMPLE_RATE / 1000 / frames;
  for (int b = 0; b < blocks; b++) {
    for (int i = 0; i < frames; i++) {
      const int16_t s = (int16_t)(8000.0f * sinf(phase));
      phase += 2.0f * (float)PI * 440.0f / (float)SAMPLE_RATE;
      if (phase > 2.0f * (float)PI) phase -= 2.0f * (float)PI;
      gBuf[2 * i] = s;
      gBuf[2 * i + 1] = s;
    }
    size_t w = 0;
    i2s_channel_write(txChan, gBuf, frames * 2 * sizeof(int16_t), &w, 1000);
  }
}

// --------------------------------------------------- paso 4: entrada (ES7210)
static bool i2sStartRx() {
  i2s_chan_config_t chanCfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
  if (i2s_new_channel(&chanCfg, nullptr, &rxChan) != ESP_OK) return false;

  i2s_std_config_t cfg = {};
  cfg.clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE);
  cfg.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,
                                                     I2S_SLOT_MODE_STEREO);
  cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
  cfg.gpio_cfg.mclk = (gpio_num_t)PIN_MCLK;
  cfg.gpio_cfg.bclk = (gpio_num_t)PIN_BCLK;
  cfg.gpio_cfg.ws   = (gpio_num_t)PIN_WS;
  cfg.gpio_cfg.din  = (gpio_num_t)PIN_DIN;
  cfg.gpio_cfg.dout = I2S_GPIO_UNUSED;

  if (i2s_channel_init_std_mode(rxChan, &cfg) != ESP_OK) return false;
  return i2s_channel_enable(rxChan) == ESP_OK;
}

static bool es7210Init() {
  bool ok = true;
  ok &= esWrite(ES7210_ADDR, 0x00, 0xFF);
  ok &= esWrite(ES7210_ADDR, 0x00, 0x41);
  ok &= esWrite(ES7210_ADDR, 0x01, 0x1F);
  ok &= esWrite(ES7210_ADDR, 0x09, 0x30);
  ok &= esWrite(ES7210_ADDR, 0x0A, 0x30);
  ok &= esWrite(ES7210_ADDR, 0x23, 0x2A);
  ok &= esWrite(ES7210_ADDR, 0x22, 0x0A);
  ok &= esWrite(ES7210_ADDR, 0x20, 0x0A);
  ok &= esWrite(ES7210_ADDR, 0x21, 0x2A);

  int r = esRead(ES7210_ADDR, 0x08);
  if (r >= 0) esWrite(ES7210_ADDR, 0x08, (uint8_t)(r & ~0x01));

  ok &= esWrite(ES7210_ADDR, 0x40, 0x43);
  ok &= esWrite(ES7210_ADDR, 0x41, 0x70);
  ok &= esWrite(ES7210_ADDR, 0x42, 0x70);
  ok &= esWrite(ES7210_ADDR, 0x07, 0x20);
  ok &= esWrite(ES7210_ADDR, 0x02, 0xC1);
  ok &= esWrite(ES7210_ADDR, 0x04, 0x01);
  ok &= esWrite(ES7210_ADDR, 0x05, 0x00);

  for (int i = 0; i < 4; i++) {
    r = esRead(ES7210_ADDR, 0x43 + i);
    if (r >= 0) esWrite(ES7210_ADDR, 0x43 + i, (uint8_t)(r & ~0x10));
  }
  ok &= esWrite(ES7210_ADDR, 0x4B, 0x00);
  r = esRead(ES7210_ADDR, 0x01);
  if (r >= 0) esWrite(ES7210_ADDR, 0x01, (uint8_t)(r & ~0x0B));
  r = esRead(ES7210_ADDR, 0x43); if (r >= 0) esWrite(ES7210_ADDR, 0x43, (uint8_t)((r & 0xF0) | 0x1A));
  r = esRead(ES7210_ADDR, 0x44); if (r >= 0) esWrite(ES7210_ADDR, 0x44, (uint8_t)((r & 0xF0) | 0x1A));

  r = esRead(ES7210_ADDR, 0x11); if (r >= 0) esWrite(ES7210_ADDR, 0x11, (uint8_t)((r & 0x1F) | 0x60));
  ok &= esWrite(ES7210_ADDR, 0x12, 0x00);
  ok &= esWrite(ES7210_ADDR, 0x01, 0x14);
  ok &= esWrite(ES7210_ADDR, 0x06, 0x00);
  ok &= esWrite(ES7210_ADDR, 0x47, 0x00);
  ok &= esWrite(ES7210_ADDR, 0x48, 0x00);
  return ok;
}

static void showMicLevels(int seconds) {
  const uint32_t t0 = millis();
  while (millis() - t0 < (uint32_t)seconds * 1000) {
    size_t br = 0;
    if (i2s_channel_read(rxChan, gBuf, sizeof(gBuf), &br, 500) != ESP_OK) {
      Serial.println(F("    error de lectura"));
      return;
    }
    const int frames = br / (2 * sizeof(int16_t));
    if (frames == 0) continue;

    double sum = 0;
    for (int i = 0; i < frames * 2; i++) sum += (double)gBuf[i] * gBuf[i];
    const float rms = (float)sqrt(sum / (frames * 2));
    const float db = (rms < 1.0f) ? -90.0f : 20.0f * log10f(rms / 32768.0f);
    Serial.printf("    nivel %6.1f dBFS\n", db);
    delay(300);
  }
}

// ------------------------------------------------------------------ setup
void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println();
  Serial.println(F("================================================"));
  Serial.println(F(" TestSonidoPlaca2 - audio con pines configurables"));
  Serial.println(F("================================================"));
  Serial.printf("SDA=%d SCL=%d MCLK=%d BCLK=%d WS=%d DIN=%d DOUT=%d PA=%d\n",
                PIN_SDA, PIN_SCL, PIN_MCLK, PIN_BCLK, PIN_WS, PIN_DIN, PIN_DOUT, PIN_PA);

  pinMode(PIN_PA, OUTPUT);
  digitalWrite(PIN_PA, HIGH);

  checkIdleLevels();
  scanCodecAddresses();

  Wire.beginTransmission(ES8311_ADDR);
  const bool has8311 = (Wire.endTransmission() == 0);
  Wire.beginTransmission(ES7210_ADDR);
  const bool has7210 = (Wire.endTransmission() == 0);

  Serial.println();
  if (has8311) {
    Serial.println(F("[3] ES8311 presente: inicializando salida"));
    if (i2sStartTx()) {
      es8311Init();
      Serial.println(F("    tono de 440 Hz, 2 segundos"));
      playTone(2000);
      i2s_channel_disable(txChan);
      i2s_del_channel(txChan);
      txChan = nullptr;
      Serial.println(F("    fin del tono"));
    } else {
      Serial.println(F("    ERROR: no se pudo iniciar I2S TX"));
    }
  } else {
    Serial.println(F("[3] ES8311 AUSENTE: no hay prueba de altavoz"));
  }

  if (has7210) {
    Serial.println(F("\n[4] ES7210 presente: inicializando microfonos"));
    if (i2sStartRx()) {
      es7210Init();
      Serial.println(F("    mide niveles 10 s: habla o da palmadas"));
      showMicLevels(10);
      i2s_channel_disable(rxChan);
      i2s_del_channel(rxChan);
      rxChan = nullptr;
    } else {
      Serial.println(F("    ERROR: no se pudo iniciar I2S RX"));
    }
  } else {
    Serial.println(F("\n[4] ES7210 AUSENTE: no hay prueba de microfono"));
  }

  if (!has8311 && !has7210) {
    Serial.println(F("\n=== RESUMEN ==="));
    Serial.println(F("No se detecto ningun codec. El modulo no esta"));
    Serial.println(F("alimentado o sus cables I2C no llegan a la placa."));
    Serial.println(F("Mide 5V entre los pines 5V y GND DEL MODULO."));
  }
  Serial.println(F("=== fin ==="));
}

void loop() {
  delay(1000);
}
