#pragma once

// ============================================================================
//  temas.h - interfaz comun de los temas del panel
// ============================================================================

#include <Arduino.h>
#include "pantalla.h"

enum class Estado : uint8_t { SinDatos, Ok, Fallo };

struct Tema {
  const char *nombre;
  uint32_t intervalo;      // ms entre actualizaciones de datos
  uint32_t msEnPantalla;   // ms que el tema permanece antes de rotar
  uint32_t ultimoMs;       // millis de la ultima actualizacion
  Estado estado;
  bool (*actualizar)();    // pide los datos; true si salio bien
  void (*dibujar)(Panel &p);
  bool (*tick)();          // opcional: true si cambio algo que redibujar
};

// Estado compartido que los temas usan al dibujar
extern String gHora;       // "15:42"
extern String gFecha;      // "Lun 23 nov"
extern bool   gRedOk;

// Instancias (definidas en cada tema .cpp)
extern Tema gClima;
extern Tema gEconomia;
extern Tema gNoticias;
