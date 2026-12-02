#pragma once

#include "esp_err.h"

/* Arranca el servidor HTTP con /, /capture, /stream y /status. */
esp_err_t web_start(void);
