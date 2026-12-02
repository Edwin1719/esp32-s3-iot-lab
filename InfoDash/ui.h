#pragma once

// ============================================================================
//  ui.h - texto, limpieza de cadenas y lectura de JSON por texto
// ============================================================================
//
//  No se usa ninguna libreria de JSON ni de fuentes: se aprovecha la fuente
//  5x7 de Adafruit_GFX y las respuestas se leen buscando claves.
// ============================================================================

#include <Arduino.h>
#include "pantalla.h"

// Convierte UTF-8 con acentos y signos a ASCII simple, porque la fuente
// 5x7 solo dibuja caracteres imprimibles ASCII.
String aAscii(const String &s);

// Quita entidades HTML (&amp; &quot; &#39; ...).
String sinEntidades(const String &s);

// Línea "etiqueta   valor" alineada a la derecha.
void filaEtiqueta(Panel &p, int y, const char *etiqueta, const String &valor,
                  uint16_t colorValor, uint8_t tam = 2);

// Texto con salto de línea automático. Devuelve la Y siguiente.
int textoEnvuelto(Panel &p, int x, int y, int ancho, const String &texto,
                  uint16_t color, uint8_t tam, int maxLineas);

// Cabecera del panel: nombre del tema a la izquierda, hora a la derecha.
void cabecera(Panel &p, const char *titulo, const String &hora);

// Barra separadora.
void separador(Panel &p, int y);

// ---- lectura de JSON/RSS por búsqueda de texto -----------------------------

// Numero que aparece tras `clave` (busca desde `desde`). NAN si no aparece.
float jsonNumero(const String &s, const char *clave, int desde = 0);

// Cadena entre comillas que aparece tras `clave`.
String jsonCadena(const String &s, const char *clave, int desde = 0);

// Posicion de `clave` a partir de `desde`, o -1.
int buscar(const String &s, const char *clave, int desde = 0);
