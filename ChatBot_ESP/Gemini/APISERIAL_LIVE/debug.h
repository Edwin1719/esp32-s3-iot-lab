/*
 * Andamiaje de diagnostico de Atlas. NO forma parte del asistente.
 *
 * Se compila solo si en APISERIAL_LIVE.ino esta:
 *     #define DEBUG_CMDS 1
 *
 * Comandos por el monitor serie (115200):
 *   h = pide un turno de texto (prueba servidor -> altavoz sin hablar)
 *   t = tono de 440 Hz (prueba la salida sin internet ni Gemini)
 *   p = pausa / reanuda el envio del microfono
 *   a = activa / desactiva la reproduccion
 */
#pragma once

// Turno de texto: ejercita la ruta de vuelta sin depender del microfono.
constexpr char TEXTO[] =
    "{\"clientContent\":{\"turns\":[{\"role\":\"user\",\"parts\":[{\"text\":"
    "\"Presentate en una sola frase, por favor.\"}]}],\"turnComplete\":true}}";

// Tono de 440 Hz: comprueba el ES8311, el amplificador y el altavoz.
static void playTone(int ms) {
  static int16_t buf[320 * 2];
  static float fase = 0.0f;
  const float paso = 2.0f * PI * 440.0f / (float)RATE_BUS;

  const int bloques = (ms * RATE_BUS / 1000) / 320;
  Serial.printf("[tono] 440 Hz, %d ms\n", ms);
  for (int b = 0; b < bloques; b++) {
    for (size_t i = 0; i < 320; i++) {
      const int16_t v = (int16_t)(9000.0f * sinf(fase));
      fase += paso;
      if (fase > 2.0f * PI) fase -= 2.0f * PI;
      buf[2 * i] = v;
      buf[2 * i + 1] = v;
    }
    size_t escrito = 0;
    i2s_channel_write(txH, buf, sizeof(buf), &escrito, 300);
  }
  Serial.println(F("[tono] fin"));
}

// Lee un comando del monitor serie y lo ejecuta.
static void debugComandos() {
  if (!Serial.available()) return;
  const int c = Serial.read();

  switch (c) {
    case 'h': case 'H':
      if (!sessionReady) { Serial.println(F("[test] sin sesion todavia")); break; }
      Serial.println(F("[test] enviando turno de texto"));
      ws.sendTXT(TEXTO);
      break;
    case 't': case 'T':
      playTone(1000);
      break;
    case 'p': case 'P':
      gMicActivo = !gMicActivo;
      Serial.printf("[test] microfono %s\n", gMicActivo ? "ACTIVO" : "PAUSADO");
      break;
    case 'a': case 'A':
      gReproducir = !gReproducir;
      Serial.printf("[test] reproduccion %s\n", gReproducir ? "ACTIVA" : "DESACTIVADA");
      break;
    default:
      break;
  }
}
