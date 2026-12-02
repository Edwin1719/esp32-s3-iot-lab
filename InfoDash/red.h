#pragma once

// ============================================================================
//  red.h - WiFi, hora NTP y peticiones HTTPS
// ============================================================================

#include <Arduino.h>

bool redConectar(uint32_t timeoutMs = 20000);
bool redConectado();
bool redSincronizarHora(uint32_t timeoutMs = 12000);

// Hora local ya aplicado el offset. Devuelve false si aun no hay hora valida.
bool redHora(int &hh, int &mm, int &ss,
             int &dia, int &mes, int &anio, int &diaSemana);

// GET con https (certificado no verificado). Devuelve true si HTTP 200.
bool redGet(const String &url, String &cuerpo, uint32_t timeoutMs = 9000);
