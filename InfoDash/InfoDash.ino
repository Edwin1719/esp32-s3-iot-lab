/*
 * ============================================================================
 *  InfoDash - panel de informacion con temas rotativos
 * ============================================================================
 *
 *  TEMAS
 *    1. CLIMA      temperatura, humedad, aire, sol   (Open-Meteo)
 *    2. ECONOMIA   TRM, Bitcoin, oro                 (datos.gov.co, CoinGecko)
 *    3. NOTICIAS   5 titulares de economia           (RSS Portafolio)
 *
 *  CONTROLES
 *    BOOT (GPIO0): pasa al siguiente tema
 *    Sin pulsar:   rota solo cada MS_ROTACION
 *
 *  ARQUITECTURA
 *    El panel pinta sobre un framebuffer en PSRAM (240x320x2 = 150 KB) y lo
 *    envia de una vez. Asi no se ve el borrado y se puede usar Adafruit_GFX
 *    para el texto sin sacrificar velocidad.
 *
 *  PINES
 *    Pantalla: SCLK=41 MOSI=40 CS=47 DC=39 RST=4 BLK=42  VCC=3V3 GND
 * ============================================================================
 */

#include <Arduino.h>

#include "config.h"
#include "pantalla.h"
#include "red.h"
#include "temas.h"
#include "ui.h"

static Panel panel;

static const int PIN_BOTON = 0;   // BOOT

// Estado compartido con los temas
String gHora  = "--:--";
String gFecha = "--- -- ---";
bool   gRedOk = false;

static Tema *const temas[] = { &gClima, &gEconomia, &gNoticias };
static const int NUM_TEMAS = sizeof(temas) / sizeof(temas[0]);

static int       indice = 0;
static uint32_t  ultimaRotacion = 0;
static int       ultimoMinuto = -1;
static bool      necesitaRedibujo = true;

// ---------------------------------------------------------------------------
static void actualizarReloj() {
  int hh, mm, ss, dia, mes, anio, dow;
  if (!redHora(hh, mm, ss, dia, mes, anio, dow)) {
    gHora = "--:--";
    gFecha = "sin hora";
    return;
  }

  static const char *dias[] = { "Dom", "Lun", "Mar", "Mie", "Jue", "Vie", "Sab" };
  static const char *meses[] = { "", "ene", "feb", "mar", "abr", "may", "jun",
                                 "jul", "ago", "sep", "oct", "nov", "dic" };

  char h[8], f[20];
  snprintf(h, sizeof(h), "%02d:%02d", hh, mm);
  snprintf(f, sizeof(f), "%s %d %s", dias[dow % 7], dia, meses[mes]);
  gHora = h;
  gFecha = f;
}

// ---------------------------------------------------------------------------
static void dibujarTodo() {
  panel.fillScreen(C_FONDO);
  temas[indice]->dibujar(panel);

  // pie comun: fecha e indicador de red
  panel.setTextSize(1);
  panel.setTextColor(C_ETIQUETA);
  panel.setCursor(8, PANTALLA_ALTO - 18);
  panel.print(gFecha);

  panel.setCursor(PANTALLA_ANCHO - 44, PANTALLA_ALTO - 18);
  panel.setTextColor(gRedOk ? C_OK : C_ALERTA);
  panel.print(gRedOk ? F("WiFi") : F("SIN RED"));

  panel.flush();
}

// ---------------------------------------------------------------------------
static void refrescarTema(int i, bool forzar) {
  Tema &t = *temas[i];
  const uint32_t ahora = millis();

  // Si el ultimo intento fallo, se espera 30 s antes de reintentar. Sin esto
  // un fallo de parseo provoca una peticion cada 40 ms.
  const uint32_t espera = (t.estado == Estado::Ok) ? t.intervalo : 30000UL;
  if (!forzar && (ahora - t.ultimoMs) < espera) return;

  Serial.printf("[tema] actualizando %s\n", t.nombre);
  const bool ok = t.actualizar();
  t.estado = ok ? Estado::Ok : Estado::Fallo;
  t.ultimoMs = ahora;
  necesitaRedibujo = true;
}

// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(600);
  Serial.println();
  Serial.println(F("========================================"));
  Serial.println(F(" InfoDash - panel de informacion"));
  Serial.println(F("========================================"));

  if (!panel.begin()) {
    Serial.println(F("ERROR: la pantalla no se inicializo"));
  } else {
    panel.fillScreen(C_FONDO);
    panel.setTextSize(2);
    panel.setTextColor(C_TITULO);
    panel.setCursor(8, 130);
    panel.print(F("InfoDash"));
    panel.setTextSize(1);
    panel.setTextColor(C_ETIQUETA);
    panel.setCursor(8, 160);
    panel.print(F("conectando..."));
    panel.flush();
  }

  pinMode(PIN_BOTON, INPUT_PULLUP);

  gRedOk = redConectar();
  if (gRedOk) {
    redSincronizarHora();
    actualizarReloj();

    // Primera carga: clima al arrancar para que el panel no salga vacio
    refrescarTema(0, true);
  }
}

// ---------------------------------------------------------------------------
void loop() {
  const uint32_t ahora = millis();

  // --- reloj -------------------------------------------------------------
  actualizarReloj();
  int hh, mm, ss, d, m, a, dow;
  if (redHora(hh, mm, ss, d, m, a, dow)) {
    if (mm != ultimoMinuto) {
      ultimoMinuto = mm;
      necesitaRedibujo = true;
    }
  }

  // --- datos del tema actual ---------------------------------------------
  refrescarTema(indice, false);

  // --- animacion propia del tema (carrusel de noticias) -------------------
  if (temas[indice]->tick && temas[indice]->tick()) {
    necesitaRedibujo = true;
  }

  // --- red ---------------------------------------------------------------
  if (!redConectado()) {
    gRedOk = false;
    if (redConectar(5000)) {
      gRedOk = true;
      redSincronizarHora(6000);
      refrescarTema(indice, true);
    }
    necesitaRedibujo = true;
  }

  // --- boton: siguiente tema ---------------------------------------------
  static uint32_t ultimaPulsacion = 0;
  if (digitalRead(PIN_BOTON) == LOW && (ahora - ultimaPulsacion) > 400) {
    ultimaPulsacion = ahora;
    indice = (indice + 1) % NUM_TEMAS;
    ultimaRotacion = ahora;
    necesitaRedibujo = true;
    refrescarTema(indice, false);
  }

  // --- rotacion automatica ------------------------------------------------
  // Cada tema decide cuanto permanece: noticias necesita mas para mostrar
  // los cinco titulares completos.
  if ((ahora - ultimaRotacion) > temas[indice]->msEnPantalla) {
    ultimaRotacion = ahora;
    indice = (indice + 1) % NUM_TEMAS;
    necesitaRedibujo = true;
    refrescarTema(indice, false);
  }

  // --- dibujo -------------------------------------------------------------
  if (necesitaRedibujo) {
    necesitaRedibujo = false;
    dibujarTodo();
  }

  delay(40);
}
