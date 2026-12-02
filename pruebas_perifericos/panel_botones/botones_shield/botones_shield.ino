/*
 * Descubrir los GPIO de los botones UP / DOWN de la shield
 * --------------------------------------------------------
 * Configura un conjunto de GPIO como entrada con pull-up y avisa
 * cuando alguno cambia a 0 (botón pulsado).
 *
 * Se excluyen:
 *   - 19/20  : USB (D-/D+), usados por el puerto serie
 *   - 33..37 : PSRAM octal
 *   - 43/44  : UART0
 *
 * Uso: abre el monitor, pulsa UP y luego DOWN, y mira qué GPIO cambia.
 */

#include <Arduino.h>

const int pines[] = {
  0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14,
  15, 16, 17, 18, 19, 20, 21, 38, 39, 40, 41, 42, 45, 46, 47, 48
};
const int N = sizeof(pines) / sizeof(pines[0]);

int anterior[N];

void setup() {
  Serial.begin(115200);
  delay(1200);
  Serial.println();
  Serial.println("=== ESCANEO DE BOTONES DE LA SHIELD ===");

  for (int i = 0; i < N; i++) {
    pinMode(pines[i], INPUT_PULLUP);
  }
  delay(100);

  for (int i = 0; i < N; i++) {
    anterior[i] = digitalRead(pines[i]);
    Serial.printf("  GPIO %2d = %d\n", pines[i], anterior[i]);
  }

  Serial.println("Pulsa UP y luego DOWN...");
  Serial.println("======================================");
}

void loop() {
  for (int i = 0; i < N; i++) {
    int v = digitalRead(pines[i]);
    if (v != anterior[i]) {
      delay(30);                        // antirrebote
      int v2 = digitalRead(pines[i]);
      if (v2 == v) {
        Serial.printf("CAMBIO  GPIO %2d -> %d\n", pines[i], v);
        anterior[i] = v;
      }
    }
  }
  delay(5);
}
