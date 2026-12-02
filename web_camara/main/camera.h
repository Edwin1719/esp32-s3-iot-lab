#pragma once

#include "esp_camera.h"
#include "esp_err.h"

/* Inicializa la cámara con el pinout verificado (ESP32-S3-EYE). */
esp_err_t camera_init(void);

/* Captura un fotograma JPEG. Devuelve NULL si falla. */
camera_fb_t *camera_capture(void);

/* Devuelve el fotograma al driver. */
void camera_return(camera_fb_t *fb);

/* Nombre del sensor detectado ("OV2640" u "desconocido"). */
const char *camera_sensor_name(void);
