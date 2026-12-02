/*
 * ============================================================================
 *  TestMicro — descubre si la placa 2 tiene un codec ES7210
 * ============================================================================
 *
 *  Solo hace un escaneo del bus I2C y reporta lo que encuentra. No configura
 *  audio ni reproduce nada.
 *
 *  Interpretacion:
 *    0x41 -> probablemente ES7210 (el codec de microfonos del kit)
 *    0x18 -> probablemente ES8311 (codec de salida)
 *    nada -> el microfono no es I2C (sera I2S puro, PDM o analogico)
 * ============================================================================
 */

#include <Arduino.h>
#include <Wire.h>

static const int PIN_SDA = 1;
static const int PIN_SCL = 2;

void setup() {
  Serial.begin(115200);
  delay(1500);

  Serial.println();
  Serial.println("=== TestMicro: escaneo I2C ===");
  Serial.printf("Chip: %s rev%u  PSRAM %u KB\n",
                ESP.getChipModel(), (unsigned)ESP.getChipRevision(),
                (unsigned)(ESP.getPsramSize() / 1024));

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(100000);
  Wire.setTimeOut(50);
  delay(20);

  int found = 0;
  Serial.println("Dir  | Posible dispositivo");
  Serial.println("-----|----------------------------------");

  for (uint8_t a = 0x01; a < 0x80; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() != 0) continue;
    found++;

    const char *who = "desconocido";
    if (a == 0x18)      who = "ES8311 (codec de salida)";
    else if (a == 0x41) who = "ES7210 (codec de microfonos)";
    else if (a == 0x40) who = "ES7210 variante / otro codec";
    else if (a == 0x34) who = "microfono / sensor I2C";
    else if (a == 0x68) who = "RTC o IMU";

    Serial.printf("0x%02X | %s\n", a, who);
  }

  Serial.println();
  if (found == 0) {
    Serial.println("No hay dispositivos I2C en GPIO1/GPIO2.");
    Serial.println("El microfono, si existe, NO usa I2C:");
    Serial.println("  - puede ser I2S puro (INMP441, ICS-43434)");
    Serial.println("  - o PDM (necesita otros pines)");
    Serial.println("  - o estar en otros GPIO");
  } else {
    Serial.printf("%d dispositivo(s) encontrados.\n", found);
  }
  Serial.println("=== fin ===");
}

void loop() {
  delay(1000);
}
