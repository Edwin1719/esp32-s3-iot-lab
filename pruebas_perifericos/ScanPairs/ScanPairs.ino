/*
 * ============================================================================
 *  ScanPairs — busca el codec de audio en varios pares de pines I2C
 * ============================================================================
 *
 *  Version rapida: solo prueba las direcciones tipicas de codec (0x18, 0x40,
 *  0x41) en cada par, con timeout corto. Asi recorre todos los pares en
 *  pocos segundos en lugar de minutos.
 *
 *  Se evitan siempre: 0, 3, 19, 20 (USB), 22-25 (no existen), 26-37 (flash y
 *  PSRAM del chip), 43, 44 (UART0) y 45, 46 (strapping).
 * ============================================================================
 */

#include <Arduino.h>
#include <Wire.h>

struct Pair { uint8_t sda; uint8_t scl; };

static const Pair kPairs[] = {
  {1, 2},   {2, 1},
  {4, 5},   {5, 4},
  {6, 7},   {7, 6},
  {8, 9},   {9, 8},
  {10, 11}, {11, 10},
  {13, 14}, {14, 13},
  {15, 16}, {16, 15},
  {17, 18}, {18, 17},
  {21, 15}, {15, 21},
  {38, 39}, {39, 38},
  {40, 41}, {41, 40},
  {47, 48}, {48, 47},
};
static const size_t kCount = sizeof(kPairs) / sizeof(kPairs[0]);

static const uint8_t kAddr[] = {0x18, 0x40, 0x41};
static const size_t kAddrCount = sizeof(kAddr) / sizeof(kAddr[0]);

static bool pinForbidden(uint8_t p) {
  if (p >= 22 && p <= 25) return true;
  if (p >= 26 && p <= 37) return true;
  if (p == 0 || p == 3 || p == 19 || p == 20) return true;
  if (p == 43 || p == 44 || p == 45 || p == 46) return true;
  return false;
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println();
  Serial.println("=== ScanPairs (rapido) ===");
  Serial.println("SDA SCL | resultado");
  Serial.println("--------|----------------------------");

  int hits = 0;

  for (size_t i = 0; i < kCount; i++) {
    const uint8_t sda = kPairs[i].sda;
    const uint8_t scl = kPairs[i].scl;
    if (pinForbidden(sda) || pinForbidden(scl)) continue;

    Wire.end();
    Wire.begin(sda, scl);
    Wire.setClock(100000);
    Wire.setTimeOut(5);
    delay(2);

    bool got = false;
    Serial.printf("%3u %3u |", sda, scl);

    for (size_t k = 0; k < kAddrCount; k++) {
      Wire.beginTransmission(kAddr[k]);
      if (Wire.endTransmission() == 0) {
        Serial.printf(" ACK 0x%02X", kAddr[k]);
        got = true;
        hits++;
      }
    }

    Serial.println(got ? "" : " -");
  }

  Serial.println();
  if (hits == 0) {
    Serial.println("NINGUN codec en ningun par.");
    Serial.println("Causa mas probable: el modulo no tiene 5V o GND.");
    Serial.println("Mide en el MODULO (no en la placa) entre 5V y GND.");
  } else {
    Serial.printf("Total ACK: %d. Mira en que par aparecio.\n", hits);
  }
  Serial.println("=== fin ===");
}

void loop() {
  delay(1000);
}
