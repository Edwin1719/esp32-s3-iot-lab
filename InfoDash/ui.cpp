#include "ui.h"
#include "config.h"

// ------------------------------------------------- conversión a ASCII simple
String aAscii(const String &s) {
  String r;
  r.reserve(s.length());
  const size_t n = s.length();

  for (size_t i = 0; i < n; i++) {
    const uint8_t c = (uint8_t)s[i];

    if (c < 0x80) {                 // ASCII normal
      r += (char)c;
      continue;
    }

    // Secuencias UTF-8 de dos bytes: 0xC3 0xXX
    if (c == 0xC3 && i + 1 < n) {
      const uint8_t d = (uint8_t)s[i + 1];
      char base = 0;
      switch (d) {
        case 0xA1: case 0xA0: base = 'a'; break;   // á à
        case 0xA9: case 0xA8: base = 'e'; break;   // é è
        case 0xAD: case 0xAC: base = 'i'; break;   // í ì
        case 0xB3: case 0xB2: base = 'o'; break;   // ó ò
        case 0xBA: case 0xB9: base = 'u'; break;   // ú ù
        case 0xB1:            base = 'n'; break;   // ñ
        case 0xBC:            base = 'u'; break;   // ü
        case 0x81: case 0x80: base = 'A'; break;   // Á À
        case 0x89: case 0x88: base = 'E'; break;   // É È
        case 0x8D: case 0x8C: base = 'I'; break;   // Í Ì
        case 0x93: case 0x92: base = 'O'; break;   // Ó Ò
        case 0x9A: case 0x99: base = 'U'; break;   // Ú Ù
        case 0x91:            base = 'N'; break;   // Ñ
        case 0x9C:            base = 'U'; break;   // Ü
        default: break;
      }
      if (base) r += base;
      i++;
      continue;
    }

    // Signos de dos bytes: ¿ ¡ « »
    if (c == 0xC2 && i + 1 < n) {
      const uint8_t d = (uint8_t)s[i + 1];
      if (d == 0xBF) r += '?';        // ¿
      else if (d == 0xA1) r += '!';   // ¡
      i++;
      continue;
    }

    // Comillas y guiones tipograficos: 0xE2 0x80 0xXX
    if (c == 0xE2 && i + 2 < n) {
      const uint8_t d = (uint8_t)s[i + 1];
      if (d == 0x80 || d == 0x81 || d == 0x82) { i += 2; continue; }
      if (d == 0x94) { r += '-'; i += 2; continue; }   // —
      if (d == 0x93) { r += '-'; i += 2; continue; }   // –
      i += 2;
      continue;
    }

    // Cualquier otra secuencia multibyte se descarta
    while (i + 1 < n && ((uint8_t)s[i + 1] & 0xC0) == 0x80) i++;
  }
  return r;
}

// ----------------------------------------------------- entidades HTML
String sinEntidades(const String &s) {
  String r;
  r.reserve(s.length());
  for (size_t i = 0; i < s.length(); i++) {
    if (s[i] != '&') { r += s[i]; continue; }

    const int guion = s.indexOf(';', i);
    if (guion < 0 || guion - i > 8) { r += s[i]; continue; }

    const String ent = s.substring(i + 1, guion);
    if      (ent == "amp")  r += '&';
    else if (ent == "quot") r += '"';
    else if (ent == "apos") r += '\'';
    else if (ent == "lt")   r += '<';
    else if (ent == "gt")   r += '>';
    else if (ent == "nbsp") r += ' ';
    else if (ent.startsWith("#")) {
      const long code = ent.substring(1).toInt();
      if (code >= 32 && code < 127) r += (char)code;
    } else {
      r += s.substring(i, guion + 1);
    }
    i = guion;
  }
  return r;
}

// ------------------------------------------------------------ búsqueda
int buscar(const String &s, const char *clave, int desde) {
  if (desde < 0) desde = 0;
  if (desde >= (int)s.length()) return -1;
  return s.indexOf(clave, desde);
}

float jsonNumero(const String &s, const char *clave, int desde) {
  const int p = buscar(s, clave, desde);
  if (p < 0) return NAN;

  int i = p + strlen(clave);
  while (i < (int)s.length()) {
    const char c = s[i];
    // se saltan separadores y aperturas de array: "clave":[12.3  o  "clave":12.3
    if (c == ' ' || c == ':' || c == '"' || c == '[' || c == ',') i++;
    else break;
  }

  const int ini = i;
  while (i < (int)s.length()) {
    const char c = s[i];
    if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E') i++;
    else break;
  }
  if (i == ini) return NAN;
  return s.substring(ini, i).toFloat();
}

String jsonCadena(const String &s, const char *clave, int desde) {
  const int p = buscar(s, clave, desde);
  if (p < 0) return "";
  int i = p + strlen(clave);
  while (i < (int)s.length() && s[i] != '"') i++;
  if (i >= (int)s.length()) return "";
  i++;
  const int ini = i;
  while (i < (int)s.length() && s[i] != '"') i++;
  return s.substring(ini, i);
}

// ------------------------------------------------------------- dibujo
void filaEtiqueta(Panel &p, int y, const char *etiqueta, const String &valor,
                  uint16_t colorValor, uint8_t tam) {
  p.setTextSize(1);
  p.setTextColor(C_ETIQUETA);
  p.setCursor(8, y + 4);
  p.print(etiqueta);

  p.setTextSize(tam);
  p.setTextColor(colorValor);
  const int16_t w = valor.length() * 6 * tam;
  p.setCursor(PANTALLA_ANCHO - 8 - w, y);
  p.print(valor);
}

int textoEnvuelto(Panel &p, int x, int y, int ancho, const String &texto,
                  uint16_t color, uint8_t tam, int maxLineas) {
  const int porLinea = ancho / (6 * tam);
  if (porLinea < 4) return y;

  p.setTextSize(tam);
  p.setTextColor(color);

  int linea = 0;
  int pos = 0;
  const int n = texto.length();

  while (pos < n && linea < maxLineas) {
    int corte = pos + porLinea;
    if (corte >= n) {
      corte = n;
    } else {
      // retroceder hasta el ultimo espacio para no partir palabras
      int esp = texto.lastIndexOf(' ', corte);
      if (esp > pos) corte = esp;
    }

    String trozo = texto.substring(pos, corte);
    trozo.trim();
    if (linea == maxLineas - 1 && corte < n) trozo += "...";

    p.setCursor(x, y + linea * (8 * tam + 2));
    p.print(trozo);

    pos = corte;
    while (pos < n && texto[pos] == ' ') pos++;
    linea++;
  }
  return y + linea * (8 * tam + 2);
}

void cabecera(Panel &p, const char *titulo, const String &hora) {
  p.fillRect(0, 0, PANTALLA_ANCHO, 26, C_LINEA);
  p.setTextSize(2);
  p.setTextColor(C_TITULO);
  p.setCursor(8, 5);
  p.print(titulo);

  p.setTextColor(C_TEXTO);
  p.setCursor(PANTALLA_ANCHO - 8 - hora.length() * 12, 5);
  p.print(hora);
}

void separador(Panel &p, int y) {
  p.drawFastHLine(8, y, PANTALLA_ANCHO - 16, C_LINEA);
}
