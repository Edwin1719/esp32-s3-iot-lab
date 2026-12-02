// ============================================================================
//  noticias.cpp - Tema 3: titulares de Portafolio (RSS)
// ============================================================================
//  Un titular a la vez, en fuente grande, para que se pueda leer de pie.
//  Cada titular permanece MS_POR_NOTICIA en pantalla y luego pasa al
//  siguiente, en ciclo. El tema completo dura MS_EN_NOTICIAS antes de que el
//  panel rote a otro tema.
// ============================================================================

#include "temas.h"
#include "ui.h"
#include "red.h"
#include "config.h"

#define MAX_TITULARES 5

static String   titulos[MAX_TITULARES];
static int      cuantos = 0;
static int      actual = 0;
static uint32_t ultimoCambio = 0;

// Recorta un titular a lo que cabe en el panel
static String limpiar(const String &bruto) {
  String s = bruto;
  s.replace("<![CDATA[", "");
  s.replace("]]>", "");
  s = sinEntidades(s);
  s = aAscii(s);
  s.trim();
  if (s.length() > 160) s = s.substring(0, 160) + "...";
  return s;
}

static bool actualizar() {
  String r;
  if (!redGet(F("https://www.portafolio.co/rss/economia.xml"), r)) return false;
  if (r.length() < 200) return false;

  cuantos = 0;
  int pos = 0;

  while (cuantos < MAX_TITULARES) {
    const int item = r.indexOf("<item>", pos);
    if (item < 0) break;

    const int ini = r.indexOf("<title>", item);
    if (ini < 0) break;
    const int fin = r.indexOf("</title>", ini);
    if (fin < 0) break;

    const String t = limpiar(r.substring(ini + 7, fin));
    if (t.length() > 10) titulos[cuantos++] = t;

    const int siguiente = r.indexOf("<item>", fin + 8);
    if (siguiente < 0) break;
    pos = siguiente;
  }

  actual = 0;
  ultimoCambio = millis();
  Serial.printf("[noticias] %d titulares\n", cuantos);
  return cuantos > 0;
}

// Avanza al siguiente titular cuando se cumple el tiempo
static bool tick() {
  if (cuantos == 0) return false;
  if (millis() - ultimoCambio < MS_POR_NOTICIA) return false;

  ultimoCambio = millis();
  actual = (actual + 1) % cuantos;
  Serial.printf("[noticias] titular %d/%d\n", actual + 1, cuantos);
  return true;
}

static void dibujar(Panel &p) {
  cabecera(p, "NOTICIAS", gHora);

  if (cuantos == 0) {
    p.setTextSize(2);
    p.setTextColor(C_ETIQUETA);
    p.setCursor(8, 130);
    p.print(F("sin titulares"));
    return;
  }

  if (actual >= cuantos) actual = 0;

  // Numero del titular, grande y a la izquierda
  char num[16];
  snprintf(num, sizeof(num), "%d", actual + 1);
  p.setTextSize(5);
  p.setTextColor(C_TITULO);
  p.setCursor(10, 40);
  p.print(num);

  p.setTextSize(1);
  p.setTextColor(C_ETIQUETA);
  p.setCursor(10, 92);
  p.printf("/ %d", cuantos);

  // Titular en fuente grande, ajustado al espacio disponible
  const int ancho = PANTALLA_ANCHO - 20;
  const String &t = titulos[actual];

  // Estimacion de lineas a tamano 2 (12 px por caracter)
  const int porLinea = ancho / 12;
  int lineas = (t.length() + porLinea - 1) / porLinea;
  if (lineas < 1) lineas = 1;
  if (lineas > 10) lineas = 10;

  const int altoLinea = 20;
  const int altoTexto = lineas * altoLinea;
  int y = 108 + (200 - altoTexto) / 2;
  if (y < 104) y = 104;

  textoEnvuelto(p, 10, y, ancho, t, C_TEXTO, 2, 10);

  // Puntos de posicion: uno por titular
  const int puntos = cuantos;
  const int anchoPunto = 16;
  const int totalPuntos = puntos * anchoPunto;
  int x = (PANTALLA_ANCHO - totalPuntos) / 2;
  for (int i = 0; i < puntos; i++) {
    p.fillCircle(x + i * anchoPunto + 5, PANTALLA_ALTO - 46, 4,
                 (i == actual) ? C_TITULO : C_LINEA);
  }

  p.setTextSize(1);
  p.setTextColor(C_ETIQUETA);
  p.setCursor(10, PANTALLA_ALTO - 34);
  p.print(F("Portafolio.co"));
}

Tema gNoticias = { "NOTICIAS", MS_NOTICIAS, MS_EN_NOTICIAS, 0, Estado::SinDatos,
                   actualizar, dibujar, tick };
