/*
 * DIAGNOSTICO_ESP - Auditoria de hardware para ESP32-S3
 * Menu por monitor serie a 115200. Core esp32 3.x.
 * Placa: "ESP32S3 Dev Module", USB Mode: CDC on Boot.
 * Licencia MIT. Se entrega TAL CUAL, sin garantia.
 *
 * 1 chip  2 mac  3 i2c  4 spi  5 gpio  6 reporte  7 reset  8 soak  9 json
 *
 * El soak test mide durante 90 s: temperatura, heap minimo y comprobacion
 * continua de la PSRAM. La opcion 9 emite un JSON de una sola linea que un
 * script puede leer para archivar o comparar dos ejecuciones.
 */

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <esp_system.h>

namespace {

constexpr uint32_t kMenuTimeout = 120000;
constexpr uint32_t kSoakMs      = 90000;    // duracion del soak test
constexpr uint32_t kSoakStepMs  = 2000;     // periodo de muestreo
constexpr int kSda = 1, kScl = 2;           // docs/pinout.md
constexpr int kSck = 12, kMiso = 13, kMosi = 11, kCs = 10;
constexpr float kTempLimitC = 85.0f;        // limite del datasheet

uint32_t gBoot = 0;

struct I2cScan  { uint8_t addr[16]; int count; };
struct SpiScan  { size_t bytes, matches; uint32_t us; };
struct GpioScan { int audited, libres, altos, bajos, raros; };

struct SoakData {
  bool     ran;
  uint32_t seconds, samples, psramErrors;
  uint32_t heapMin, psramMin;
  float    tMin, tMax;
  bool     tempValid;
};

SoakData gSoak = {};

// Se omite un pin solo si tocarlo puede romper el arranque o la memoria.
// El resto se DESCUBRE en ejecucion: no hay lista fija de pines "buenos".
bool pinReserved(uint8_t g) {
  if (g >= 22 && g <= 25) return true;                      // no existen en el S3
  if (g == 19 || g == 20) return true;                      // USB nativo
  if (g >= 26 && g <= 37) return true;                      // bus Flash/PSRAM
  if (g == 0 || g == 3 || g == 45 || g == 46) return true;  // strapping de arranque
  if (g == 43 || g == 44) return true;                      // UART0 / CH343 del modulo
  return false;
}

const char *resetTxt(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:   return "power-on";
    case ESP_RST_EXT:       return "pin EN";
    case ESP_RST_SW:        return "software";
    case ESP_RST_PANIC:     return "panico";
    case ESP_RST_INT_WDT:   return "wdt irq";
    case ESP_RST_TASK_WDT:  return "wdt tarea";
    case ESP_RST_BROWNOUT:  return "brownout";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    default:                return "otro";
  }
}

bool readLine(char *buf, size_t cap) {
  size_t n = 0;
  const uint32_t t0 = millis();
  while (millis() - t0 < kMenuTimeout) {
    while (Serial.available()) {
      const int c = Serial.read();
      if (c < 0 || c == '\r') continue;
      if (c == '\n') { buf[n] = '\0'; return true; }
      if (n < cap - 1) buf[n++] = static_cast<char>(c);
    }
    delay(5);
  }
  buf[n] = '\0';
  return false;
}

// temperatureRead() devuelve NAN si el sensor falla; hay que comprobarlo.
bool readTemp(float &t) {
  t = temperatureRead();
  return !isnan(t);
}

// Escribe y relee un patron con semilla distinta en cada pasada, para no
// validar dos veces la misma direccion con los mismos datos.
bool psramPattern(uint8_t *buf, size_t n, uint32_t seed) {
  for (size_t i = 0; i < n; i++) {
    buf[i] = static_cast<uint8_t>((i * 7u + 13u + seed) & 0xFF);
  }
  for (size_t i = 0; i < n; i++) {
    if (buf[i] != static_cast<uint8_t>((i * 7u + 13u + seed) & 0xFF)) return false;
  }
  return true;
}

bool psramQuick(bool &present) {
  present = ESP.getPsramSize() > 0;
  if (!present) return true;
  uint8_t *buf = static_cast<uint8_t *>(ps_malloc(2048));
  const bool ok = (buf != nullptr) && psramPattern(buf, 2048, 0);
  if (buf) free(buf);
  return ok;
}

I2cScan scanI2c() {
  I2cScan r = {};
  Wire.begin(kSda, kScl);
  Wire.setClock(100000);
  Wire.setTimeOut(50);          // sin esto un bus colgado bloquea para siempre
  for (uint8_t a = 0x01; a < 0x80; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0 && r.count < 16) r.addr[r.count++] = a;
  }
  return r;
}

SpiScan runSpi() {
  SpiScan r = {};
  r.bytes = 32;
  SPI.begin(kSck, kMiso, kMosi, kCs);
  pinMode(kCs, OUTPUT);
  digitalWrite(kCs, HIGH);

  uint8_t tx[32], rx[32];
  for (size_t i = 0; i < r.bytes; i++) tx[i] = static_cast<uint8_t>(0xA5 ^ (i * 3u));

  const uint32_t t0 = micros();
  digitalWrite(kCs, LOW);
  for (size_t i = 0; i < r.bytes; i++) rx[i] = SPI.transfer(tx[i]);
  digitalWrite(kCs, HIGH);
  r.us = micros() - t0;
  SPI.end();

  for (size_t i = 0; i < r.bytes; i++) if (rx[i] == tx[i]) r.matches++;
  return r;
}

GpioScan scanGpio(bool verbose) {
  GpioScan r = {};
  for (uint8_t g = 0; g <= 48; g++) {
    if (pinReserved(g)) continue;
    r.audited++;

    pinMode(g, INPUT_PULLUP);
    delay(2);
    const int up = digitalRead(g);
    pinMode(g, INPUT_PULLDOWN);
    delay(2);
    const int dn = digitalRead(g);

    const char *kind = "libre";
    if (up == HIGH && dn == LOW)       { kind = "libre";   r.libres++; }
    else if (up == HIGH && dn == HIGH) { kind = "en alto"; r.altos++;  }
    else if (up == LOW  && dn == LOW)   { kind = "en bajo"; r.bajos++;  }
    else                               { kind = "anomalo"; r.raros++;  }

    if (verbose && (up != HIGH || dn != LOW)) {
      Serial.printf("    GPIO %2u  %-8s (up=%d dn=%d)\n", g, kind, up, dn);
    }
  }
  return r;
}

// ------------------------------------------------------------------ pruebas

void testChip() {
  const uint32_t hTotal = ESP.getHeapSize();
  const uint32_t hFree  = ESP.getFreeHeap();

  Serial.printf("\n[1] %s rev%u  %u nucleos  %u MHz  reset=%s\n",
                ESP.getChipModel(), (unsigned)ESP.getChipRevision(),
                (unsigned)ESP.getChipCores(), (unsigned)ESP.getCpuFreqMHz(),
                resetTxt(esp_reset_reason()));
  Serial.printf("    SRAM %u/%u KB libres (%u%%)  minimo %u B\n",
                (unsigned)(hFree / 1024), (unsigned)(hTotal / 1024),
                hTotal ? (unsigned)((hFree * 100ULL) / hTotal) : 0,
                (unsigned)ESP.getMinFreeHeap());
  Serial.printf("    Flash %u MB @ %u MHz  sketch %u/%u B\n",
                (unsigned)(ESP.getFlashChipSize() >> 20),
                (unsigned)(ESP.getFlashChipSpeed() / 1000000),
                (unsigned)ESP.getSketchSize(),
                (unsigned)ESP.getFreeSketchSpace());

  float t;
  if (readTemp(t)) Serial.printf("    Temperatura %0.1f C\n", t);
  else             Serial.println("    Temperatura: sensor no disponible");

  bool present;
  const bool ok = psramQuick(present);
  if (present) {
    Serial.printf("    PSRAM %u MB  %u KB libres  R/W: %s\n",
                  (unsigned)(ESP.getPsramSize() >> 20),
                  (unsigned)(ESP.getFreePsram() / 1024),
                  ok ? "OK" : "FALLO");
  } else {
    Serial.println("    PSRAM: no presente");
  }
}

void testMac() {
  const uint64_t m = ESP.getEfuseMac();
  uint8_t b[6];
  // getEfuseMac() deja el primer octeto de la MAC en el byte menos
  // significativo: hay que leer de LSB a MSB, no al reves.
  for (int i = 0; i < 6; i++) b[i] = static_cast<uint8_t>(m >> (8 * i));

  Serial.printf("\n[2] MAC eFuse %02X:%02X:%02X:%02X:%02X:%02X (%s)\n",
                b[0], b[1], b[2], b[3], b[4], b[5],
                (b[0] & 0x02) ? "local" : "universal");
}

void testI2c() {
  Serial.printf("\n[3] I2C SDA=%d SCL=%d\n", kSda, kScl);
  const I2cScan s = scanI2c();
  for (int i = 0; i < s.count; i++) Serial.printf("    0x%02X\n", s.addr[i]);
  Serial.printf("    %d dispositivo(s)\n", s.count);
}

void testSpi() {
  Serial.printf("\n[4] SPI SCK=%d MISO=%d MOSI=%d CS=%d\n", kSck, kMiso, kMosi, kCs);
  const SpiScan s = runSpi();
  Serial.printf("    %u B en %lu us, coincidencias %u/%u\n",
                (unsigned)s.bytes, (unsigned long)s.us,
                (unsigned)s.matches, (unsigned)s.bytes);
  Serial.printf("    %s\n", s.matches == s.bytes ? "loopback OK"
                          : s.matches == 0          ? "sin loopback (normal sin puente)"
                                                    : "coincidencia parcial");
}

void testGpio() {
  Serial.println("\n[5] GPIO: descubrimiento por pull-up / pull-down");
  const GpioScan g = scanGpio(true);

  Serial.printf("    Descubiertos %d pines auditables: %d libres, %d en alto, "
                "%d en bajo", g.audited, g.libres, g.altos, g.bajos);
  if (g.raros) Serial.printf(", %d anomalos", g.raros);
  Serial.println();
  Serial.println("    Un pin libre puede usarse. En alto/bajo hay algo conectado:");
  Serial.println("    el nivel no dice QUE es, eso lo da el esquematico de la placa.");
}

void testReport() {
  const uint64_t m = ESP.getEfuseMac();
  uint8_t b[6];
  // getEfuseMac() deja el primer octeto de la MAC en el byte menos
  // significativo: hay que leer de LSB a MSB, no al reves.
  for (int i = 0; i < 6; i++) b[i] = static_cast<uint8_t>(m >> (8 * i));
  float t;
  const bool hasT = readTemp(t);
  bool present;
  const bool psOk = psramQuick(present);

  Serial.println("\n[6] Reporte");
  Serial.println("```markdown");
  Serial.printf("# ESP32-S3 %s rev%u\n\n", ESP.getChipModel(),
                (unsigned)ESP.getChipRevision());
  Serial.printf("- MAC: %02X:%02X:%02X:%02X:%02X:%02X\n", b[0], b[1], b[2], b[3], b[4], b[5]);
  Serial.printf("- CPU: %u MHz, %u nucleos\n",
                (unsigned)ESP.getCpuFreqMHz(), (unsigned)ESP.getChipCores());
  Serial.printf("- SRAM: %u/%u KB\n", (unsigned)(ESP.getFreeHeap() / 1024),
                (unsigned)(ESP.getHeapSize() / 1024));
  Serial.printf("- Flash: %u MB\n", (unsigned)(ESP.getFlashChipSize() >> 20));
  Serial.printf("- PSRAM: %u MB (%s)\n", (unsigned)(ESP.getPsramSize() >> 20),
                present ? (psOk ? "R/W OK" : "R/W FALLO") : "no presente");
  if (hasT) Serial.printf("- Temperatura: %0.1f C\n", t);
  Serial.printf("- Reset: %s\n", resetTxt(esp_reset_reason()));
  Serial.printf("- Uptime: %lu s\n", (unsigned long)((millis() - gBoot) / 1000));
  Serial.println("```");
}

void testSoak() {
  Serial.printf("\n[8] SOAK TEST %lu s (tecla q para abortar)\n",
                (unsigned long)(kSoakMs / 1000));

  const size_t n = 4096;
  uint8_t *buf = static_cast<uint8_t *>(ps_malloc(n));
  if (!buf && ESP.getPsramSize() > 0) {
    Serial.println("    ps_malloc fallo con PSRAM presente: eso ya es un fallo.");
  }

  SoakData d = {};
  d.ran = true;
  d.heapMin = 0xFFFFFFFFu;
  d.psramMin = 0xFFFFFFFFu;
  d.tMin = 999.0f;
  d.tMax = -999.0f;

  const uint32_t t0 = millis();

  while (millis() - t0 < kSoakMs) {
    float t;
    if (readTemp(t)) {
      d.tempValid = true;
      if (t < d.tMin) d.tMin = t;
      if (t > d.tMax) d.tMax = t;
    }

    const uint32_t h = ESP.getFreeHeap();
    if (h < d.heapMin) d.heapMin = h;

    if (ESP.getPsramSize() > 0) {
      const uint32_t p = ESP.getFreePsram();
      if (p < d.psramMin) d.psramMin = p;
    }

    if (buf && !psramPattern(buf, n, d.samples)) d.psramErrors++;
    d.samples++;

    if (Serial.available()) {
      const int c = Serial.peek();
      if (c == 'q' || c == 'Q') {
        Serial.read();
        Serial.println("    abortado por el usuario");
        break;
      }
      Serial.read();               // descarta ruido del monitor
    }

    delay(kSoakStepMs);
  }

  if (buf) free(buf);
  d.seconds = (millis() - t0) / 1000;
  gSoak = d;

  Serial.printf("    %lu s, %lu muestras\n",
                (unsigned long)d.seconds, (unsigned long)d.samples);
  if (d.tempValid) {
    Serial.printf("    Temperatura: min %0.1f max %0.1f C (limite %0.0f)\n",
                  d.tMin, d.tMax, kTempLimitC);
  }
  Serial.printf("    Heap minimo: %u B\n", (unsigned)d.heapMin);
  if (ESP.getPsramSize() > 0) {
    Serial.printf("    PSRAM libre minima: %u KB, errores de patron: %lu\n",
                  (unsigned)(d.psramMin / 1024), (unsigned long)d.psramErrors);
  }

  const bool rwOk   = (d.psramErrors == 0);
  const bool tempOk = !d.tempValid || (d.tMax <= kTempLimitC);
  Serial.printf("    Integridad: %s\n",
                (rwOk && tempOk) ? "OK" : "REVISAR");
}

void testJson() {
  const I2cScan  i2c = scanI2c();
  const SpiScan  spi = runSpi();
  const GpioScan gp  = scanGpio(false);

  bool present;
  const bool psOk = psramQuick(present);

  float t;
  const bool hasT = readTemp(t);

  const uint64_t m = ESP.getEfuseMac();
  uint8_t b[6];
  // getEfuseMac() deja el primer octeto de la MAC en el byte menos
  // significativo: hay que leer de LSB a MSB, no al reves.
  for (int i = 0; i < 6; i++) b[i] = static_cast<uint8_t>(m >> (8 * i));

  Serial.println("\n[9] JSON");
  Serial.printf("{\"diag\":{\"fw\":\"1.0.0\",\"chip\":{\"model\":\"%s\",\"rev\":%u,"
                "\"cores\":%u,\"mhz\":%u,\"reset\":\"%s\"},",
                ESP.getChipModel(), (unsigned)ESP.getChipRevision(),
                (unsigned)ESP.getChipCores(), (unsigned)ESP.getCpuFreqMHz(),
                resetTxt(esp_reset_reason()));
  Serial.printf("\"mac\":\"%02X:%02X:%02X:%02X:%02X:%02X\",",
                b[0], b[1], b[2], b[3], b[4], b[5]);
  Serial.printf("\"mem\":{\"sram_total\":%u,\"sram_free\":%u,\"sram_min\":%u,"
                "\"flash_mb\":%u,\"sketch\":%u,\"psram_mb\":%u,\"psram_free\":%u},",
                (unsigned)ESP.getHeapSize(), (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getMinFreeHeap(),
                (unsigned)(ESP.getFlashChipSize() >> 20),
                (unsigned)ESP.getSketchSize(),
                (unsigned)(ESP.getPsramSize() >> 20),
                (unsigned)ESP.getFreePsram());
  Serial.printf("\"psram\":{\"present\":%s,\"rw\":\"%s\"},",
                present ? "true" : "false", present ? (psOk ? "OK" : "FALLO") : "n/a");
  Serial.print("\"temp\":");
  if (hasT) Serial.printf("%0.1f,", t); else Serial.print("null,");

  Serial.printf("\"i2c\":{\"sda\":%d,\"scl\":%d,\"count\":%d,\"addr\":[",
                kSda, kScl, i2c.count);
  for (int i = 0; i < i2c.count; i++) Serial.printf("%s%d", i ? "," : "", i2c.addr[i]);
  Serial.print("]},");

  Serial.printf("\"spi\":{\"bytes\":%u,\"matches\":%u,\"micros\":%lu,\"loopback\":%s},",
                (unsigned)spi.bytes, (unsigned)spi.matches, (unsigned long)spi.us,
                (spi.matches == spi.bytes) ? "true" : "false");

  Serial.printf("\"gpio\":{\"audited\":%d,\"free\":%d,\"high\":%d,\"low\":%d,"
                "\"anomalous\":%d},",
                gp.audited, gp.libres, gp.altos, gp.bajos, gp.raros);

  Serial.printf("\"soak\":{\"ran\":%s", gSoak.ran ? "true" : "false");
  if (gSoak.ran) {
    Serial.printf(",\"seconds\":%lu,\"samples\":%lu,\"psram_errors\":%lu,"
                  "\"heap_min\":%u",
                  (unsigned long)gSoak.seconds, (unsigned long)gSoak.samples,
                  (unsigned long)gSoak.psramErrors, (unsigned)gSoak.heapMin);
    if (gSoak.tempValid) {
      Serial.printf(",\"temp_min\":%0.1f,\"temp_max\":%0.1f",
                    gSoak.tMin, gSoak.tMax);
    }
  }
  Serial.println("}}}");
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(2000);                    // margen para el monitor USB CDC
  gBoot = millis();
  Serial.printf("\nDIAGNOSTICO_ESP | %s rev%u | arranque: %s\n",
                ESP.getChipModel(), (unsigned)ESP.getChipRevision(),
                resetTxt(esp_reset_reason()));
}

void loop() {
  Serial.print("\n1 chip  2 mac  3 i2c  4 spi  5 gpio  6 reporte  "
               "7 reset  8 soak  9 json  > ");

  char line[8];
  if (!readLine(line, sizeof line)) {
    Serial.println("\n  sin entrada, reintento");
    return;
  }

  int opt = 0;
  for (const char *p = line; *p; p++) {
    if (*p >= '1' && *p <= '9') { opt = *p - '0'; break; }
  }

  switch (opt) {
    case 1: testChip();   break;
    case 2: testMac();    break;
    case 3: testI2c();    break;
    case 4: testSpi();    break;
    case 5: testGpio();   break;
    case 6: testReport(); break;
    case 7:
      Serial.println("\n  reiniciando");
      delay(300);
      ESP.restart();
      break;
    case 8: testSoak();   break;
    case 9: testJson();   break;
    default:
      Serial.println("  opcion no valida (1-9)");
  }
}
