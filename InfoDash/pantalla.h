#pragma once

// ============================================================================
//  pantalla.h - ST7789 240x320 con framebuffer en PSRAM
// ============================================================================
//
//  Hereda de Adafruit_GFX para tener texto y primitivas sin escribirlas, y
//  pinta sobre un framebuffer en PSRAM. El envio a la pantalla se hace de una
//  sola vez con flush(), que evita el parpadeo de dibujar pixel a pixel por SPI.
//
//  PINES (placa 2)
//    SCLK=41  MOSI/SDA=40  CS=47  DC=39  RST=4  BLK=42
//    VCC=3V3  GND
// ============================================================================

#include <Arduino.h>
#include <Adafruit_GFX.h>

#define PANTALLA_ANCHO 240
#define PANTALLA_ALTO  320

class Panel : public Adafruit_GFX {
 public:
  Panel();
  bool begin();
  void flush();
  bool listo() const { return ok; }

  void drawPixel(int16_t x, int16_t y, uint16_t color) override;
  void fillScreen(uint16_t color) override;

 private:
  uint16_t *fb = nullptr;
  bool ok = false;
};
