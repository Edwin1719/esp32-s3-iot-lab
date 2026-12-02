#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

/*
 * ============================================================================
 *  Seleccion del modelo de camara
 * ============================================================================
 *
 *  ESTA ES LA LINEA QUE HAY QUE MIRAR SI LA CAMARA NO ARRANCA.
 *
 *  El pinout NO se deduce del conector FPC: el conector es hardware, y el
 *  driver esp_camera necesita que le digas en QUE GPIO esta cada senal.
 *  Cada modelo de placa usa una tabla distinta.
 *
 *  Para esta placa: CAMERA_MODEL_ESP32S3_EYE
 *
 *  Comprobado contra docs/pinout.md de este proyecto (verificado en
 *  laboratorio: sensor PID 0x26 = OV2640, 5 fotogramas capturados):
 *
 *      XCLK  15      PCLK  13      VSYNC  6      HREF  7
 *      SIOD   4      SIOC   5
 *      D0..D7 = 11, 9, 8, 10, 12, 18, 17, 16
 *
 *  Coincide 13 de 13 con CAMERA_MODEL_ESP32S3_EYE de camera_pins.h.
 *
 *  POR QUE NO CAMERA_MODEL_ESP_EYE:
 *    ESP_EYE es del ESP32 clasico. Usa GPIO34-39 y GPIO22, que en el
 *    ESP32-S3 no existen como GPIO (34-39 son la PSRAM octal). El sketch
 *    COMPILA igual, porque los pines son solo numeros; falla al ejecutar,
 *    en esp_camera_init(), sin encontrar el sensor.
 *
 *  ADVERTENCIA DE PINES:
 *    En este modelo SIOD = GPIO4, que en esta placa es tambien el RST de la
 *    pantalla TFT. No uses camara y pantalla a la vez sin resolver el
 *    conflicto (ver docs/pinout.md).
 *
 *  REQUISITOS:
 *    - PSRAM obligatoria para UXGA y calidad alta (aqui hay 8 MB OPI).
 *    - Esquema de particiones con al menos 3 MB para la app.
 */

// ============================================================================
//  Modelos disponibles (deja SOLO UNO sin comentar)
// ============================================================================

// --- ESP32 clasico ---
//#define CAMERA_MODEL_WROVER_KIT          // tiene PSRAM
//#define CAMERA_MODEL_ESP_EYE             // tiene PSRAM  <-- NO usar en ESP32-S3
//#define CAMERA_MODEL_AI_THINKER          // tiene PSRAM
//#define CAMERA_MODEL_TTGO_T_JOURNAL      // sin PSRAM
//#define CAMERA_MODEL_M5STACK_PSRAM
//#define CAMERA_MODEL_M5STACK_V2_PSRAM
//#define CAMERA_MODEL_M5STACK_WIDE
//#define CAMERA_MODEL_M5STACK_ESP32CAM    // sin PSRAM
//#define CAMERA_MODEL_M5STACK_UNITCAM     // sin PSRAM

// --- Espressif ESP32-S3 ---
#define CAMERA_MODEL_ESP32S3_EYE           // <-- ESTA ES LA TUYA (tiene PSRAM)
//#define CAMERA_MODEL_ESP32S3_CAM_LCD
//#define CAMERA_MODEL_XIAO_ESP32S3
//#define CAMERA_MODEL_M5STACK_CAMS3_UNIT
//#define CAMERA_MODEL_DFRobot_FireBeetle2_ESP32S3
//#define CAMERA_MODEL_DFRobot_Romeo_ESP32S3

// --- ESP32-S2 / internos ---
//#define CAMERA_MODEL_ESP32S2_CAM_BOARD
//#define CAMERA_MODEL_ESP32_CAM_BOARD

#include "camera_pins.h"

#endif  // BOARD_CONFIG_H
