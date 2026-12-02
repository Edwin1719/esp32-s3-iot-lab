#include "pantalla.h"
#include <SPI.h>

// ------------------------------------------------------------------- pines
static const int PIN_SCLK = 41;
static const int PIN_MOSI = 40;
static const int PIN_CS   = 47;
static const int PIN_DC   = 39;
static const int PIN_RST  = 4;
static const int PIN_BLK  = 42;

static SPISettings gSpi(40000000, MSBFIRST, SPI_MODE0);

static inline void csLow()  { digitalWrite(PIN_CS, LOW); }
static inline void csHigh() { digitalWrite(PIN_CS, HIGH); }

static void cmd(uint8_t c) {
  digitalWrite(PIN_DC, LOW);
  csLow(); SPI.write(c); csHigh();
}

static void data8(uint8_t d) {
  digitalWrite(PIN_DC, HIGH);
  csLow(); SPI.write(d); csHigh();
}

static void data16(uint16_t v) {
  digitalWrite(PIN_DC, HIGH);
  csLow(); SPI.write16(v); csHigh();
}

static void setWindow(int x0, int y0, int x1, int y1) {
  cmd(0x2A); data16(x0); data16(x1);
  cmd(0x2B); data16(y0); data16(y1);
  cmd(0x2C);
}

// ------------------------------------------------------------------ driver
Panel::Panel() : Adafruit_GFX(PANTALLA_ANCHO, PANTALLA_ALTO) {}

bool Panel::begin() {
  pinMode(PIN_CS, OUTPUT);  csHigh();
  pinMode(PIN_DC, OUTPUT);  digitalWrite(PIN_DC, HIGH);
  pinMode(PIN_RST, OUTPUT);
  pinMode(PIN_BLK, OUTPUT);
  digitalWrite(PIN_BLK, HIGH);

  SPI.begin(PIN_SCLK, -1, PIN_MOSI, PIN_CS);
  SPI.beginTransaction(gSpi);

  digitalWrite(PIN_RST, HIGH); delay(5);
  digitalWrite(PIN_RST, LOW);  delay(20);
  digitalWrite(PIN_RST, HIGH); delay(120);

  cmd(0x01); delay(150);            // SWRESET
  cmd(0x11); delay(120);            // SLPOUT
  cmd(0x36); data8(0x00);           // MADCTL
  cmd(0x3A); data8(0x55);           // 16 bits/pixel
  cmd(0xB2); data8(0x0C); data8(0x0C); data8(0x00); data8(0x33); data8(0x33);
  cmd(0xB7); data8(0x35);
  cmd(0xBB); data8(0x19);
  cmd(0xC0); data8(0x2C);
  cmd(0xC2); data8(0x01);
  cmd(0xC3); data8(0x12);
  cmd(0xC4); data8(0x20);
  cmd(0xC6); data8(0x0F);
  cmd(0xD0); data8(0xA4); data8(0xA1);
  cmd(0xE0);
  const uint8_t gp[] = {0xD0,0x04,0x0D,0x11,0x13,0x2B,0x3F,0x54,0x4C,0x18,0x0D,0x0B,0x1F,0x23};
  for (uint8_t b : gp) data8(b);
  cmd(0xE1);
  const uint8_t gn[] = {0xD0,0x04,0x0C,0x11,0x13,0x2C,0x3F,0x44,0x51,0x2F,0x1F,0x1F,0x20,0x23};
  for (uint8_t b : gn) data8(b);
  cmd(0x21);                        // INVON
  cmd(0x13); delay(10);
  cmd(0x29); delay(50);

  const size_t bytes = (size_t)PANTALLA_ANCHO * PANTALLA_ALTO * 2;
  fb = (uint16_t *)ps_malloc(bytes);
  if (!fb) {
    Serial.println(F("[pantalla] ERROR: sin memoria para el framebuffer"));
    return false;
  }
  memset(fb, 0, bytes);
  ok = true;
  return true;
}

// El framebuffer guarda los bytes ya intercambiados: el ST7789 espera el byte
// alto primero y el ESP32 es little-endian.
void Panel::drawPixel(int16_t x, int16_t y, uint16_t color) {
  if (!fb) return;
  if (x < 0 || y < 0 || x >= PANTALLA_ANCHO || y >= PANTALLA_ALTO) return;
  fb[(int32_t)y * PANTALLA_ANCHO + x] = __builtin_bswap16(color);
}

void Panel::fillScreen(uint16_t color) {
  if (!fb) return;
  const uint16_t c = __builtin_bswap16(color);
  const int32_t n = (int32_t)PANTALLA_ANCHO * PANTALLA_ALTO;
  for (int32_t i = 0; i < n; i++) fb[i] = c;
}

void Panel::flush() {
  if (!fb) return;
  setWindow(0, 0, PANTALLA_ANCHO - 1, PANTALLA_ALTO - 1);
  digitalWrite(PIN_DC, HIGH);
  csLow();
  const uint8_t *p = (const uint8_t *)fb;
  size_t resto = (size_t)PANTALLA_ANCHO * PANTALLA_ALTO * 2;
  while (resto) {
    const size_t bloque = resto > 8192 ? 8192 : resto;
    SPI.writeBytes(p, bloque);
    p += bloque;
    resto -= bloque;
  }
  csHigh();
}
