#pragma once

#include <stdbool.h>

#include "esp_err.h"

/* Arranca Wi-Fi: modo STA si hay credenciales; si falla, modo AP. */
esp_err_t wifi_start(void);

bool wifi_is_connected(void);
bool wifi_is_ap(void);

/* IP actual del equipo ("192.168.4.1" en modo AP). */
const char *wifi_ip(void);
