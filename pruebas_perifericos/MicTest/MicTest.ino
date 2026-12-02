/*
 * ============================================================================
 *  MicTest — prueba de captura de audio con el ES7210 (LAFVIN)
 * ============================================================================
 *
 *  Que hace:
 *    1. Escanea el I2C y confirma que el ES7210 responde en 0x41.
 *    2. Lo inicializa para 16 kHz, 16 bits, 2 microfonos, ganancia 30 dB.
 *    3. Arranca I2S en RECEPCION (DIN = GPIO12) y dibuja un vúmetro.
 *
 *  NO reproduce sonido: solo escucha. Es el complemento de AudioTest.
 *
 *  COMO USARLO:
 *    - Abre el monitor a 115200.
 *    - Habla cerca del modulo o da palmadas.
 *    - La barra debe moverse y el valor en dB subir.
 *    - En silencio la barra queda casi vacia (-70 dB o menos).
 *
 *  Si la barra NO se mueve al hablar, el microfono no esta llegando:
 *  revisa DIN (GPIO12) y que el modulo tenga 5 V y GND.
 *
 *  Pines: SDA 1, SCL 2, MCLK 38, BCLK 14, WS 13, DIN 12.
 * ============================================================================
 */

#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include "driver/i2s_std.h"

// ------------------------------------------------------------------ pines
static const int PIN_SDA  = 1;
static const int PIN_SCL  = 2;
static const int PIN_MCLK = 38;
static const int PIN_BCLK = 14;
static const int PIN_WS   = 13;
static const int PIN_DIN  = 12;   // salida del ES7210 -> entrada del ESP32

static const uint8_t  ES7210_ADDR = 0x41;   // direccion de 7 bits
static const uint32_t SAMPLE_RATE = 16000;

static const int kFrames = 256;
static int16_t gBuf[kFrames * 2];           // 2 canales (MIC1, MIC2)

static i2s_chan_handle_t rxChan = nullptr;

// ------------------------------------------------------------------- I2C
static bool w(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(ES7210_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

static int rd(uint8_t reg) {
  Wire.beginTransmission(ES7210_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(ES7210_ADDR, (uint8_t)1) != 1) return -1;
  return Wire.available() ? Wire.read() : -1;
}

/*
 * Secuencia del ES7210 extraida del driver de Espressif (ES7210.h).
 * Valores para MCLK = 4,096 MHz y LRCK = 16 kHz
 * (coeficiente {4096000, 16000}: adc_div 1, dll 1, doubler 1, osr 0x20,
 *  lrck_h 0x01, lrck_l 0x00).
 *
 * Modo SLAVE (el ESP32 genera MCLK/BCLK/LRCK) y 2 microfonos a 30 dB.
 */
static bool es7210Init() {
  bool ok = true;

  // reset y estados
  ok &= w(0x00, 0xFF);
  ok &= w(0x00, 0x41);
  ok &= w(0x01, 0x1F);
  ok &= w(0x09, 0x30);
  ok &= w(0x0A, 0x30);
  ok &= w(0x23, 0x2A);
  ok &= w(0x22, 0x0A);
  ok &= w(0x20, 0x0A);
  ok &= w(0x21, 0x2A);

  // SLAVE: bit 0 de REG08 a 0
  int r = rd(0x08);
  if (r >= 0) w(0x08, (uint8_t)(r & ~0x01));

  // alimentacion analogica y bias de los microfonos
  ok &= w(0x40, 0x43);
  ok &= w(0x41, 0x70);
  ok &= w(0x42, 0x70);

  // divisores para 16 kHz con MCLK de 4,096 MHz
  ok &= w(0x07, 0x20);   // osr
  ok &= w(0x02, 0xC1);   // adc_div 1, doubler 1, dll 1
  ok &= w(0x04, 0x01);   // LRCK alto
  ok &= w(0x05, 0x00);   // LRCK bajo

  // --- microfonos 1 y 2 ---
  for (int i = 0; i < 4; i++) {
    r = rd(0x43 + i);
    if (r >= 0) w(0x43 + i, (uint8_t)(r & ~0x10));
  }
  ok &= w(0x4B, 0xFF);
  ok &= w(0x4C, 0xFF);

  r = rd(0x01);
  if (r >= 0) w(0x01, (uint8_t)(r & ~0x0B));   // queda 0x14, enciende ADC
  ok &= w(0x4B, 0x00);

  r = rd(0x43); if (r >= 0) w(0x43, (uint8_t)(r | 0x10));
  r = rd(0x44); if (r >= 0) w(0x44, (uint8_t)(r | 0x10));

  // --- ganancia 30 dB (valor 10 en la escala del chip) ---
  r = rd(0x43); if (r >= 0) w(0x43, (uint8_t)((r & 0xF0) | 0x0A));
  r = rd(0x44); if (r >= 0) w(0x44, (uint8_t)((r & 0xF0) | 0x0A));

  // --- interfaz: I2S, 16 bits ---
  r = rd(0x11); if (r >= 0) w(0x11, (uint8_t)((r & 0x1F) | 0x60));
  r = rd(0x11); if (r >= 0) w(0x11, (uint8_t)(r & 0xFC));
  ok &= w(0x12, 0x00);   // no TDM

  // --- arranque ---
  ok &= w(0x01, 0x14);   // relojes del ADC activos
  ok &= w(0x06, 0x00);   // sin power down
  ok &= w(0x40, 0x43);
  ok &= w(0x47, 0x00);
  ok &= w(0x48, 0x00);
  ok &= w(0x49, 0x00);
  ok &= w(0x4A, 0x00);

  return ok;
}

// ------------------------------------------------------------------- I2S
static bool i2sStartRx() {
  i2s_chan_config_t chanCfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  if (i2s_new_channel(&chanCfg, nullptr, &rxChan) != ESP_OK) return false;

  i2s_std_config_t cfg = {};
  cfg.clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE);
  cfg.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,
                                                     I2S_SLOT_MODE_STEREO);
  cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;   // 4,096 MHz
  cfg.gpio_cfg.mclk = (gpio_num_t)PIN_MCLK;
  cfg.gpio_cfg.bclk = (gpio_num_t)PIN_BCLK;
  cfg.gpio_cfg.ws   = (gpio_num_t)PIN_WS;
  cfg.gpio_cfg.din  = (gpio_num_t)PIN_DIN;
  cfg.gpio_cfg.dout = I2S_GPIO_UNUSED;

  if (i2s_channel_init_std_mode(rxChan, &cfg) != ESP_OK) return false;
  return i2s_channel_enable(rxChan) == ESP_OK;
}

// ------------------------------------------------------------------ nivel
static float rmsToDbfs(float rms) {
  if (rms < 1.0f) return -90.0f;
  float db = 20.0f * log10f(rms / 32768.0f);
  return db < -90.0f ? -90.0f : db;
}

// Cambia la ganancia de los dos microfonos sin recompilar: 24, 30 y 37,5 dB.
static void applyGain(uint8_t gain) {
  for (uint8_t reg = 0x43; reg <= 0x44; reg++) {
    const int r = rd(reg);
    if (r >= 0) w(reg, (uint8_t)((r & 0xF0) | (gain & 0x0F)));
  }
}

static void cycleGain() {
  static const uint8_t seq[]   = {8, 10, 14};             // 24 / 30 / 37,5 dB
  static const char   *names[] = {"24 dB", "30 dB", "37.5 dB"};
  static int idx = 1;                                     // arranca en 30 dB
  idx = (idx + 1) % 3;
  applyGain(seq[idx]);
  Serial.printf("\n  Ganancia -> %s   (REG43=0x%02X)\n\n",
                names[idx], rd(0x43) & 0xFF);
}

// ------------------------------------------------------------------ setup
void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println();
  Serial.println(F("=================================================="));
  Serial.println(F(" MicTest - ES7210 (microfonos del modulo LAFVIN)"));
  Serial.println(F("=================================================="));

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(100000);
  Wire.setTimeOut(50);
  delay(20);

  Wire.beginTransmission(ES7210_ADDR);
  if (Wire.endTransmission() != 0) {
    Serial.println(F("\n  El ES7210 no responde en 0x41."));
    Serial.println(F("  Revisa SDA/SCL (GPIO1/GPIO2) y que el modulo tenga 5V."));
    return;
  }
  Serial.println(F("  ES7210 responde en 0x41."));

  if (!es7210Init()) {
    Serial.println(F("  AVISO: alguna escritura I2C fallo; sigo igual."));
  }
  Serial.printf("  ES7210 configurado. REG43=0x%02X REG44=0x%02X REG11=0x%02X\n",
                rd(0x43) & 0xFF, rd(0x44) & 0xFF, rd(0x11) & 0xFF);

  if (!i2sStartRx()) {
    Serial.println(F("  ERROR: no se pudo arrancar el I2S en recepcion."));
    return;
  }
  Serial.printf("  I2S RX OK: MCLK=%d BCLK=%d WS=%d DIN=%d @ %lu Hz\n",
                PIN_MCLK, PIN_BCLK, PIN_WS, PIN_DIN, (unsigned long)SAMPLE_RATE);
  Serial.println(F("\n  Habla cerca del modulo o da palmadas."));
  Serial.println(F("  Una linea cada 300 ms: actual, pico de la ventana y PICO absoluto."));
  Serial.println(F("  Comandos:  r = reiniciar el pico     g = cambiar ganancia"));
  Serial.println(F("  Tras una palmada, mira la columna PICO antes de que se reinicie.\n"));

  delay(300);
}

// ------------------------------------------------------------------- loop
void loop() {
  static uint32_t lastPrint = 0;
  static float    windowPeak = -90.0f;   // pico desde la ultima impresion
  static float    absPeak    = -90.0f;   // pico desde el arranque o el ultimo 'r'

  size_t bytesRead = 0;
  if (i2s_channel_read(rxChan, gBuf, sizeof(gBuf), &bytesRead, 1000) != ESP_OK) {
    Serial.println(F("  error de lectura I2S"));
    delay(200);
    return;
  }

  // --- comandos por el monitor ---
  if (Serial.available()) {
    const int c = Serial.read();
    if (c == 'r' || c == 'R') {
      absPeak = -90.0f;
      Serial.println(F("\n  pico reiniciado\n"));
    } else if (c == 'g' || c == 'G') {
      cycleGain();
    }
  }

  if (bytesRead == 0) return;

  const int frames = bytesRead / (sizeof(int16_t) * 2);

  double sumL = 0, sumR = 0;
  for (int i = 0; i < frames; i++) {
    const int16_t l = gBuf[2 * i];
    const int16_t r = gBuf[2 * i + 1];
    sumL += (double)l * l;
    sumR += (double)r * r;
  }
  const float dbL = rmsToDbfs((float)sqrt(sumL / frames));
  const float dbR = rmsToDbfs((float)sqrt(sumR / frames));
  const float db  = (dbL > dbR) ? dbL : dbR;

  if (db > windowPeak) windowPeak = db;
  if (db > absPeak)    absPeak    = db;

  // Una linea cada 300 ms: suficiente para ver el movimiento y poder copiar.
  if (millis() - lastPrint < 300) return;
  lastPrint = millis();

  // barra de -70 a -10 dB, 24 caracteres
  int bars = (int)((db + 70.0f) / 60.0f * 24.0f);
  if (bars < 0) bars = 0;
  if (bars > 24) bars = 24;
  char line[32];
  for (int i = 0; i < 24; i++) line[i] = (i < bars) ? '#' : '.';
  line[24] = '\0';

  Serial.printf("  %6.1f dB |%s|  ventana %6.1f  PICO %6.1f\n",
                db, line, windowPeak, absPeak);

  windowPeak = -90.0f;
}
