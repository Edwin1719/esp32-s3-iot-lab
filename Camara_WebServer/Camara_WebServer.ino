/*
 * ============================================================================
 *  Camara_WebServer
 * ============================================================================
 *
 *  Servidor web con camara para ESP32-S3: streaming MJPEG en vivo, captura
 *  JPEG/BMP y control del sensor desde el navegador.
 *
 *  Basado en el ejemplo oficial CameraWebServer de Espressif (esp32-camera).
 *  Esta version solo cambia la configuracion de placa y anade diagnosticos
 *  por puerto serie; la logica HTTP (app_httpd.cpp) es la original.
 *
 *  PLACA: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM), camara OV2640
 *         montada en el conector FPC propio de la placa.
 *  MODELO: CAMERA_MODEL_ESP32S3_EYE  (ver board_config.h)
 *
 * ----------------------------------------------------------------------------
 *  ANTES DE COMPILAR
 * ----------------------------------------------------------------------------
 *  1. Rellena secrets.h con tu red WiFi de 2.4 GHz.
 *  2. Herramientas -> Placa: "ESP32S3 Dev Module" con estas opciones:
 *
 *       USB CDC On Boot ....... Enabled      (para ver el monitor serie)
 *       Flash Size ............. 16MB (128Mb)
 *       PSRAM .................. OPI PSRAM    (obligatorio para UXGA)
 *       Partition Scheme ....... Custom       (usa partitions.csv, 4 MB app)
 *       Flash Mode ............. QIO 80MHz
 *       CPU Frequency .......... 240MHz
 *
 *  3. Monitor Serie a 115200 baudios.
 *
 * ----------------------------------------------------------------------------
 *  QUE ESPERAR POR EL PUERTO SERIE
 * ----------------------------------------------------------------------------
 *  Se imprime el mapa de pines efectivo, el estado de la PSRAM, el PID del
 *  sensor y la IP asignada. Si la camara falla, se explica el codigo de error.
 *
 *  PID del sensor: 0x26 = OV2640, 0x36 = OV3660, 0x56 = OV5640.
 *  En esta placa debe salir 0x26.
 *
 * ----------------------------------------------------------------------------
 *  URLS UNA VEZ CONECTADO
 * ----------------------------------------------------------------------------
 *      http://<IP>/            pagina de control con el visor
 *      http://<IP>/stream      solo el MJPEG (para incrustar)
 *      http://<IP>/capture     una foto JPEG
 *      http://<IP>/status      estado del sensor en JSON
 *
 *  El stream se sirve en el puerto 81; la pagina de control en el 80.
 *
 * ----------------------------------------------------------------------------
 *  LICENCIA
 * ----------------------------------------------------------------------------
 *  El codigo original de Espressif es Apache-2.0 (ver cabecera de
 *  app_httpd.cpp). Los cambios de este proyecto mantienen la misma licencia.
 * ============================================================================
 */

#include <Arduino.h>
#include "esp_camera.h"
#include <WiFi.h>

#include "board_config.h"
#include "secrets.h"

void startCameraServer();
void setupLedFlash();

// ----------------------------------------------------------------------------
//  Inicializacion de la camara
// ----------------------------------------------------------------------------
static bool initCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;

  // Mapa de pines segun el modelo elegido en board_config.h
  config.pin_d0       = Y2_GPIO_NUM;
  config.pin_d1       = Y3_GPIO_NUM;
  config.pin_d2       = Y4_GPIO_NUM;
  config.pin_d3       = Y5_GPIO_NUM;
  config.pin_d4       = Y6_GPIO_NUM;
  config.pin_d5       = Y7_GPIO_NUM;
  config.pin_d6       = Y8_GPIO_NUM;
  config.pin_d7       = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;

  config.xclk_freq_hz = 20000000;
  config.frame_size   = FRAMESIZE_UXGA;
  config.pixel_format = PIXFORMAT_JPEG;   // necesario para streaming
  config.grab_mode    = CAMERA_GRAB_WHEN_EMPTY;
  config.fb_location  = CAMERA_FB_IN_PSRAM;
  config.jpeg_quality = 12;
  config.fb_count     = 1;

  // Con PSRAM se puede usar UXGA y doble buffer.
  if (config.pixel_format == PIXFORMAT_JPEG) {
    if (psramFound()) {
      config.jpeg_quality = 10;
      config.fb_count     = 2;
      config.grab_mode    = CAMERA_GRAB_LATEST;
    } else {
      config.frame_size  = FRAMESIZE_SVGA;
      config.fb_location = CAMERA_FB_IN_DRAM;
    }
  }

  const esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("\nERROR: esp_camera_init() = 0x%X\n", err);
    Serial.println("Pistas:");
    Serial.println("  0x101 ESP_ERR_NO_MEM .......... PSRAM desactivada o fb_count alto.");
    Serial.println("                                 Activa 'OPI PSRAM' en Herramientas.");
    Serial.println("  0x105 ESP_ERR_NOT_FOUND ....... no encuentra el sensor por SCCB.");
    Serial.println("                                 Revisa el modelo en board_config.h");
    Serial.println("                                 y que el flex este bien asentado.");
    Serial.println("  0x103 ESP_ERR_INVALID_STATE ... driver ya inicializado.");
    return false;
  }
  return true;
}

// ----------------------------------------------------------------------------
//  Ajustes del sensor y comprobacion de identidad
// ----------------------------------------------------------------------------
static void configureSensor() {
  sensor_t *s = esp_camera_sensor_get();
  if (s == nullptr) {
    Serial.println("AVISO: esp_camera_sensor_get() devolvio NULL.");
    return;
  }

  Serial.print("Sensor detectado: PID=0x");
  Serial.print(s->id.PID, HEX);
  switch (s->id.PID) {
    case OV2640_PID: Serial.println(" (OV2640)"); break;
    case OV3660_PID: Serial.println(" (OV3660)"); break;
    case OV5640_PID: Serial.println(" (OV5640)"); break;
    default:         Serial.println(" (desconocido)"); break;
  }

  // El OV3660 sale invertido y con colores saturados.
  if (s->id.PID == OV3660_PID) {
    s->set_vflip(s, 1);
    s->set_brightness(s, 1);
    s->set_saturation(s, -2);
  }

  // Arrancar en QVGA da mas fotogramas por segundo; se sube desde la web.
  if (s->pixformat == PIXFORMAT_JPEG) {
    s->set_framesize(s, FRAMESIZE_QVGA);
  }

#if defined(CAMERA_MODEL_ESP32S3_EYE)
  s->set_vflip(s, 1);
#endif
}

// ----------------------------------------------------------------------------
//  setup
// ----------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  Serial.setDebugOutput(true);
  delay(1500);                 // margen para que el monitor USB CDC enganche

  Serial.println();
  Serial.println("==================================================");
  Serial.println(" Camara_WebServer - ESP32-S3");
  Serial.println("==================================================");

  // --- Mapa de pines efectivo: lo primero que hay que revisar si falla ---
  Serial.printf("Modelo compilado : %s\n",
#if defined(CAMERA_MODEL_ESP32S3_EYE)
                "ESP32S3_EYE"
#else
                "OTRO (revisa board_config.h)"
#endif
  );
  Serial.printf("XCLK=%d  PCLK=%d  VSYNC=%d  HREF=%d  SIOD=%d  SIOC=%d\n",
                XCLK_GPIO_NUM, PCLK_GPIO_NUM, VSYNC_GPIO_NUM,
                HREF_GPIO_NUM, SIOD_GPIO_NUM, SIOC_GPIO_NUM);
  Serial.printf("Datos D0..D7    : %d %d %d %d %d %d %d %d\n",
                Y2_GPIO_NUM, Y3_GPIO_NUM, Y4_GPIO_NUM, Y5_GPIO_NUM,
                Y6_GPIO_NUM, Y7_GPIO_NUM, Y8_GPIO_NUM, Y9_GPIO_NUM);

  if (SIOD_GPIO_NUM == 4) {
    Serial.println("Aviso: SIOD=GPIO4. Si conectas la pantalla TFT, su RST usa");
    Serial.println("       ese mismo pin: no uses camara y pantalla a la vez.");
  }

  // --- Memoria ---
  Serial.printf("PSRAM            : %s (%u KB libres)\n",
                psramFound() ? "detectada" : "NO DETECTADA",
                (unsigned)(ESP.getFreePsram() / 1024));
  if (!psramFound()) {
    Serial.println("Sin PSRAM el ejemplo cae a SVGA y calidad baja.");
    Serial.println("Activa 'OPI PSRAM' en Herramientas -> PSRAM.");
  }

  // --- Camara ---
  if (!initCamera()) {
    Serial.println("Inicializacion abortada. Reinicia tras corregir la causa.");
    return;
  }
  configureSensor();

#if defined(LED_GPIO_NUM)
  setupLedFlash();
#endif

  // --- WiFi ---
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  WiFi.setSleep(false);        // imprescindible para streaming fluido

  Serial.printf("Conectando a \"%s\"", WIFI_SSID);
  const uint32_t t0 = millis();
  bool warned = false;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    if (!warned && millis() - t0 > 30000) {
      warned = true;
      Serial.println();
      Serial.println("AVISO: 30 s sin conectar. Comprueba:");
      Serial.println("  - SSID y clave en secrets.h");
      Serial.println("  - que la red sea de 2.4 GHz (el ESP32-S3 no ve 5 GHz)");
      Serial.println("  - que el router no tenga aislamiento de clientes");
    }
  }

  Serial.println();
  Serial.println("WiFi conectado");
  Serial.printf("IP              : %s\n", WiFi.localIP().toString().c_str());
  Serial.printf("RSSI            : %d dBm\n", WiFi.RSSI());

  startCameraServer();

  Serial.println();
  Serial.println("Listo. Abre en el navegador:");
  Serial.printf("  http://%s/          (control + visor)\n",
                WiFi.localIP().toString().c_str());
  Serial.printf("  http://%s:81/stream (solo MJPEG, OJO: puerto 81)\n",
                WiFi.localIP().toString().c_str());
  Serial.printf("  http://%s/capture   (foto JPEG)\n",
                WiFi.localIP().toString().c_str());
  Serial.printf("  http://%s/status    (JSON del sensor)\n",
                WiFi.localIP().toString().c_str());
  Serial.printf("Heap libre: %u B | PSRAM libre: %u B\n",
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
  Serial.println("==================================================");
}

// ----------------------------------------------------------------------------
//  loop
// ----------------------------------------------------------------------------
void loop() {
  // El servidor HTTP corre en su propia tarea; aqui no hay nada que hacer.
  // Se informa del estado cada 30 s para vigilar fugas de memoria.
  static uint32_t lastReport = 0;
  const uint32_t now = millis();
  if (now - lastReport >= 30000) {
    lastReport = now;
    Serial.printf("[%lus] heap=%u  psram=%u  rssi=%d\n",
                  (unsigned long)(now / 1000),
                  (unsigned)ESP.getFreeHeap(),
                  (unsigned)ESP.getFreePsram(),
                  WiFi.RSSI());
  }
  delay(1000);
}
