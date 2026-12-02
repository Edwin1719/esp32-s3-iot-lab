/*
 * ============================================================================
 *  TestPantalla — ST7789 240x320 por SPI, sin librerias externas
 * ============================================================================
 *
 *  Driver minimo del controlador ST7789. Se usa aqui en lugar de Adafruit
 *  porque esa libreria llama a SPI.begin() sin pines en initSPI() y
 *  reasignaria el bus a los GPIO por defecto, ignorando los de esta placa.
 *
 *  PINES (segun docs/pinout.md)
 *    SCLK -> GPIO41     MOSI(SDA) -> GPIO40
 *    CS   -> GPIO47     DC        -> GPIO39
 *    RST  -> GPIO4      BLK       -> GPIO42
 *    VCC  -> 3V3        GND       -> GND
 *
 *  QUE HACE
 *    1. Inicializa el panel y lo deja encendido.
 *    2. Pinta pantallas de color solido (rojo, verde, azul, blanco, negro).
 *    3. Pinta un patron con marcas en las esquinas para revelar la orientacion.
 *    4. Recorre las 4 rotaciones, 3 segundos cada una, y lo informa por serie.
 *
 *  Si ves colores correctos -> el cableado y el panel estan bien.
 *  Si no ves nada pero el LED de la placa vive -> revisar BLK, RST y CS.
 * ============================================================================
 */

#include <Arduino.h>
#include <SPI.h>

// ------------------------------------------------------------------- pines
static const int PIN_SCLK = 41;
static const int PIN_MOSI = 40;
static const int PIN_CS   = 47;
static const int PIN_DC   = 39;
static const int PIN_RST  = 4;
static const int PIN_BLK  = 42;

static const int W = 240;
static const int H = 320;

static SPISettings gSpi(20000000, MSBFIRST, SPI_MODE0);  // 20 MHz

// --------------------------------------------------------------- bajo nivel
static inline void csLow()  { digitalWrite(PIN_CS, LOW); }
static inline void csHigh() { digitalWrite(PIN_CS, HIGH); }

static void cmd(uint8_t c) {
  digitalWrite(PIN_DC, LOW);
  csLow();
  SPI.write(c);
  csHigh();
}

static void data8(uint8_t d) {
  digitalWrite(PIN_DC, HIGH);
  csLow();
  SPI.write(d);
  csHigh();
}

static void data16(uint16_t v) {
  digitalWrite(PIN_DC, HIGH);
  csLow();
  SPI.write16(v);
  csHigh();
}

// Ventana de escritura: todo lo que se envie despues cae dentro
static void setWindow(int x0, int y0, int x1, int y1) {
  cmd(0x2A);
  data16(x0); data16(x1);
  cmd(0x2B);
  data16(y0); data16(y1);
  cmd(0x2C);   // RAMWR
}

// --------------------------------------------------------------- init panel
static void initPanel() {
  pinMode(PIN_CS, OUTPUT);  csHigh();
  pinMode(PIN_DC, OUTPUT);  digitalWrite(PIN_DC, HIGH);
  pinMode(PIN_RST, OUTPUT);
  pinMode(PIN_BLK, OUTPUT);
  digitalWrite(PIN_BLK, HIGH);      // retroiluminacion

  // Reset por hardware
  digitalWrite(PIN_RST, HIGH); delay(5);
  digitalWrite(PIN_RST, LOW);  delay(20);
  digitalWrite(PIN_RST, HIGH); delay(120);

  cmd(0x01); delay(150);            // SWRESET
  cmd(0x11); delay(120);            // SLPOUT

  cmd(0x36); data8(0x00);           // MADCTL: rotacion 0
  cmd(0x3A); data8(0x55);           // COLMOD: 16 bits/pixel

  cmd(0xB2); data8(0x0C); data8(0x0C); data8(0x00); data8(0x33); data8(0x33);
  cmd(0xB7); data8(0x35);           // GCTRL
  cmd(0xBB); data8(0x19);           // VCOMS
  cmd(0xC0); data8(0x2C);           // LCMCTRL
  cmd(0xC2); data8(0x01);           // VDVVRHEN
  cmd(0xC3); data8(0x12);           // VRHS
  cmd(0xC4); data8(0x20);           // VDVS
  cmd(0xC6); data8(0x0F);           // FRCTRL2: 60 Hz
  cmd(0xD0); data8(0xA4); data8(0xA1);

  cmd(0xE0);                        // gamma positiva
  const uint8_t gp[] = {0xD0,0x04,0x0D,0x11,0x13,0x2B,0x3F,0x54,0x4C,0x18,0x0D,0x0B,0x1F,0x23};
  for (uint8_t b : gp) data8(b);

  cmd(0xE1);                        // gamma negativa
  const uint8_t gn[] = {0xD0,0x04,0x0C,0x11,0x13,0x2C,0x3F,0x44,0x51,0x2F,0x1F,0x1F,0x20,0x23};
  for (uint8_t b : gn) data8(b);

  cmd(0x21);                        // INVON: estos paneles IPS lo necesitan
  cmd(0x13);                        // NORON
  delay(10);
  cmd(0x29);                        // DISPON
  delay(50);
}

// ---------------------------------------------------------------- dibujado
static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static void fillScreen(uint16_t color) {
  setWindow(0, 0, W - 1, H - 1);
  digitalWrite(PIN_DC, HIGH);
  csLow();
  const uint8_t hi = color >> 8, lo = color & 0xFF;
  const int n = W * H;
  for (int i = 0; i < n; i++) { SPI.write(hi); SPI.write(lo); }
  csHigh();
}

static void fillRect(int x, int y, int w, int h, uint16_t color) {
  if (w <= 0 || h <= 0) return;
  setWindow(x, y, x + w - 1, y + h - 1);
  digitalWrite(PIN_DC, HIGH);
  csLow();
  const uint8_t hi = color >> 8, lo = color & 0xFF;
  const int n = w * h;
  for (int i = 0; i < n; i++) { SPI.write(hi); SPI.write(lo); }
  csHigh();
}

static void setRotation(uint8_t r) {
  // MADCTL: 0x00, 0x60, 0xC0, 0xA0
  static const uint8_t mad[] = {0x00, 0x60, 0xC0, 0xA0};
  cmd(0x36);
  data8(mad[r & 3]);
}

// Patron que revela orientacion: marcas distintas en cada esquina
static void drawOrientationPattern(uint16_t bg) {
  fillScreen(bg);

  // borde
  fillRect(0, 0, W, 4, rgb(255,255,255));
  fillRect(0, H-4, W, 4, rgb(255,255,255));
  fillRect(0, 0, 4, H, rgb(255,255,255));
  fillRect(W-4, 0, 4, H, rgb(255,255,255));

  // esquina superior izquierda: ROJO (la marca de referencia)
  fillRect(10, 10, 60, 40, rgb(255,0,0));
  // esquina superior derecha: VERDE
  fillRect(W-70, 10, 60, 40, rgb(0,255,0));
  // esquina inferior izquierda: AZUL
  fillRect(10, H-50, 60, 40, rgb(0,0,255));
  // esquina inferior derecha: AMARILLO
  fillRect(W-70, H-50, 60, 40, rgb(255,255,0));

  // barras de color centradas
  const uint16_t bars[] = {rgb(255,255,255), rgb(255,255,0), rgb(0,255,255),
                           rgb(0,255,0), rgb(255,0,255), rgb(255,0,0),
                           rgb(0,0,255), rgb(0,0,0)};
  const int bw = W / 8;
  for (int i = 0; i < 8; i++) {
    fillRect(i * bw, H/2 - 30, bw, 60, bars[i]);
  }
}

// ------------------------------------------------------------------ setup
void setup() {
  Serial.begin(115200);
  delay(1200);
  Serial.println();
  Serial.println("=== TestPantalla ST7789 ===");

  SPI.begin(PIN_SCLK, -1, PIN_MOSI, PIN_CS);
  SPI.beginTransaction(gSpi);

  Serial.printf("SPI: SCLK=%d MOSI=%d CS=%d DC=%d RST=%d BLK=%d\n",
                PIN_SCLK, PIN_MOSI, PIN_CS, PIN_DC, PIN_RST, PIN_BLK);

  initPanel();
  Serial.println("init OK");

  // Colores solidos: si estos no se ven, el problema es de cableado
  Serial.println("rojo");   fillScreen(rgb(255,0,0));   delay(2500);
  Serial.println("verde");  fillScreen(rgb(0,255,0));   delay(2500);
  Serial.println("azul");   fillScreen(rgb(0,0,255));   delay(2500);
  Serial.println("blanco"); fillScreen(rgb(255,255,255)); delay(2500);
  Serial.println("negro");  fillScreen(rgb(0,0,0));     delay(1500);

  Serial.println("patron de orientacion");
  drawOrientationPattern(rgb(20,20,20));
  delay(4000);
}

// ------------------------------------------------------------------- loop
void loop() {
  // Recorre las 4 rotaciones para identificar la correcta
  for (uint8_t r = 0; r < 4; r++) {
    setRotation(r);
    Serial.printf("rotacion %u\n", r);
    drawOrientationPattern(rgb(20,20,20));
    delay(6000);
  }
}
