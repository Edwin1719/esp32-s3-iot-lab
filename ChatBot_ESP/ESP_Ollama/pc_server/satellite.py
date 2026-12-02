#!/usr/bin/env python3
"""Servidor satélite: ESP32-S3 como micrófono/altavoz, tu Atlas como cerebro.

No reimplementa nada del asistente. Importa tu paquete `atlas` y reutiliza:

    atlas.core.config.load_settings      modelo, voz, prompt, VAD, historial
    atlas.llm.client.VoiceClient         ASR, chat en streaming y TTS
    atlas.audio.dialog.ContinuousDetector  detección de turno (probada)
    atlas.core.audio_utils.wav_to_pcm    lectura de WAV con cabecera falsa
    atlas.core.text_utils.to_speech_text limpieza de markdown para voz

Lo único propio es el transporte: WebSocket, remuestreo 24k→16k por frase y
el troceado en frases para empezar a hablar antes de que el modelo termine.

Protocolo:
    ESP32 -> PC   binario  PCM16 mono 16 kHz (bloques de 1024 B)
    ESP32 -> PC   texto    {"type":"hello","rate":16000}
    PC -> ESP32   binario  PCM16 mono 16 kHz (remuestreado desde 24 kHz)
    PC -> ESP32   texto    {"type":"turn_end"} | {"type":"heard","text":...}
                           {"type":"error","msg":...} | {"type":"greeting"}

Uso (con el entorno ollama_voice activado):
    python satellite.py
    python satellite.py --atlas-path "C:\\...\\atlas-local-voice" --greet --verbose
"""
from __future__ import annotations

import argparse
import asyncio
import json
import re
import sys
import time
import traceback
from difflib import SequenceMatcher
from collections import deque
from dataclasses import replace
from pathlib import Path
from types import SimpleNamespace

import numpy as np
import websockets

RUTA_ATLAS_POR_DEFECTO = r"C:\Users\EdwinQuintero\Documents\Anaconda 3\atlas-local-voice"
RATE_IN = 16000        # micrófono del ESP32
RATE_TTS = 24000       # lo que devuelve el TTS
FRAME_OUT = 2048       # bytes por trama enviada al ESP32 (64 ms)


# --------------------------------------------------------------------------
#  Importación del proyecto Atlas
# --------------------------------------------------------------------------
def cargar_atlas(ruta: str) -> SimpleNamespace:
    """Añade el proyecto al path e importa solo lo necesario."""
    base = Path(ruta).expanduser()
    if not (base / "atlas").is_dir():
        print("[!] No encuentro el paquete 'atlas' en {}".format(base))
        print("    Pasa la ruta correcta con --atlas-path")
        sys.exit(1)
    sys.path.insert(0, str(base))

    try:
        from atlas.core.config import load_settings
        from atlas.llm.client import OllamaError, VoiceClient
        from atlas.audio.dialog import (
            OVERFLOW, SPEECH_START, TURN_READY, ContinuousDetector,
        )
        from atlas.core.audio_utils import wav_to_pcm
        from atlas.core.text_utils import to_speech_text
    except ImportError as exc:
        print("[!] No se pudo importar Atlas: {}".format(exc))
        print("    ¿Está activado el entorno? conda activate ollama_voice")
        sys.exit(1)

    return SimpleNamespace(
        load_settings=load_settings,
        VoiceClient=VoiceClient,
        OllamaError=OllamaError,
        ContinuousDetector=ContinuousDetector,
        TURN_READY=TURN_READY,
        OVERFLOW=OVERFLOW,
        SPEECH_START=SPEECH_START,
        wav_to_pcm=wav_to_pcm,
        to_speech_text=to_speech_text,
    )


# --------------------------------------------------------------------------
#  Remuestreador 24 kHz -> 16 kHz (lineal, con estado entre frases)
# --------------------------------------------------------------------------
class Resampler:
    def __init__(self, src: int = RATE_TTS, dst: int = RATE_IN) -> None:
        self._step = src / float(dst)
        self._pos = 0.0
        self._tail = np.zeros(0, dtype=np.float32)

    def process(self, pcm: bytes) -> np.ndarray:
        x = np.frombuffer(pcm, dtype=np.int16).astype(np.float32)
        if x.size == 0:
            return np.zeros(0, dtype=np.int16)
        buf = np.concatenate([self._tail, x])
        if buf.size < 2:
            self._tail = buf
            return np.zeros(0, dtype=np.int16)

        salida = []
        pos = self._pos
        while pos + 1.0 < buf.size:
            i = int(pos)
            frac = pos - i
            salida.append(buf[i] + (buf[i + 1] - buf[i]) * frac)
            pos += self._step

        corte = min(int(pos), buf.size - 1)
        self._tail = buf[corte:]
        self._pos = pos - corte
        if not salida:
            return np.zeros(0, dtype=np.int16)
        return np.clip(np.asarray(salida), -32768, 32767).astype(np.int16)


# --------------------------------------------------------------------------
#  Frases: hablar antes de que el modelo termine
# --------------------------------------------------------------------------
class SentenceSplitter:
    MIN_CHARS = 30
    MAX_CHARS = 220

    def __init__(self) -> None:
        self._buf = ""

    def push(self, token: str) -> list[str]:
        self._buf += token
        listas: list[str] = []
        while True:
            corte = self._corte()
            if corte < 0:
                break
            trozo = self._buf[:corte + 1].strip()
            self._buf = self._buf[corte + 1:].lstrip()
            if trozo:
                listas.append(trozo)
        return listas

    def _corte(self) -> int:
        n = len(self._buf)
        for i, ch in enumerate(self._buf):
            if ch not in ".!?":
                continue
            fin = i + 1 >= n
            espacio = (not fin) and self._buf[i + 1] in " \n"
            if not (fin or espacio):
                continue
            if len(self._buf[:i + 1].strip()) >= self.MIN_CHARS:
                return i
        if n > self.MAX_CHARS:
            corte = self._buf.rfind(",", 0, self.MAX_CHARS)
            if corte < 0:
                corte = self._buf.rfind(" ", 0, self.MAX_CHARS)
            if corte > 0:
                return corte
        return -1

    def flush(self) -> str:
        resto = self._buf.strip()
        self._buf = ""
        return resto


# --------------------------------------------------------------------------
#  Palabra de activación (Vosk, gramática cerrada)
# --------------------------------------------------------------------------
class WakeWord:
    """Detecta una sola palabra sin conexión y sin claves.

    Reconocimiento libre (no gramática cerrada: esa forzaba «atlas» en todo).
    Se busca la palabra entre los tokens, tolerando variantes cercanas
    («atlás», «atlass») y pegados («atlasatlas»). `gain` amplifica el audio
    que ve Vosk: con micrófonos bajos el modelo pequeño no reconoce nada.
    """

    def __init__(self, ruta: Path, palabra: str, gain: float = 1.0,
                 verbose: bool = False) -> None:
        try:
            from vosk import KaldiRecognizer, Model, SetLogLevel
        except ImportError as exc:
            raise RuntimeError(
                "falta el paquete vosk (python -m pip install vosk)"
            ) from exc
        if not ruta.is_dir():
            raise RuntimeError("no encuentro el modelo de Vosk en {}".format(ruta))

        SetLogLevel(-1)
        self._modelo = Model(str(ruta))
        self._palabra = palabra.strip().lower()
        self._gain = float(gain)
        self._verbose = verbose
        self._rec = KaldiRecognizer(self._modelo, RATE_IN)
        self._rec.SetWords(False)
        self.ultimo = ""            # ultimo texto reconocido (diagnostico)

    def reset(self) -> None:
        self._rec.Reset()
        self.ultimo = ""

    def _amplificar(self, chunk: bytes) -> bytes:
        if self._gain == 1.0:
            return chunk
        x = np.frombuffer(chunk, dtype=np.int16).astype(np.float32) * self._gain
        return np.clip(x, -32768, 32767).astype(np.int16).tobytes()

    def _coincide(self, texto: str) -> bool:
        for tok in texto.split():
            if self._palabra in tok:
                return True
            if SequenceMatcher(None, tok, self._palabra).ratio() >= 0.8:
                return True
        return False

    def feed(self, chunk: bytes) -> bool:
        chunk = self._amplificar(chunk)
        if self._rec.AcceptWaveform(chunk):
            texto = json.loads(self._rec.Result()).get("text", "")
        else:
            texto = json.loads(self._rec.PartialResult()).get("partial", "")
        if self._verbose and texto and texto != self.ultimo:
            print("[vosk] oigo: {!r}".format(texto))
        self.ultimo = texto
        if texto and self._coincide(texto):
            self._rec.Reset()
            self.ultimo = ""
            return True
        return False


# --------------------------------------------------------------------------
#  Sesión: un ESP32 conectado
# --------------------------------------------------------------------------
class Session:
    def __init__(self, ws, atlas: SimpleNamespace, settings, client, args,
                 wake: "WakeWord | None" = None) -> None:
        self.ws = ws
        self.atlas = atlas
        self.settings = settings
        self.client = client
        self.args = args
        self.wake = wake
        self.atento = False
        self._atento_desde = 0.0
        # Pre-roll: Vosk avisa de la palabra con ~400 ms de retraso. Sin guardar
        # el audio previo se perdía el principio de la pregunta y la
        # transcripción salía vacía: «[u] ()». 50 bloques = 1,6 s.
        self._previos: deque[bytes] = deque(maxlen=50)
        self.detector = atlas.ContinuousDetector(
            rate=settings.sample_rate,
            preroll_s=settings.preroll_s,
            silence_s=settings.vad_silence_s,
            min_speech_s=settings.vad_min_speech_s,
            max_turn_s=settings.vad_max_turn_s,
        )
        self.rs = Resampler()
        self.historial: list[dict] = []
        self.hablando = False
        self.turno = None
        self._ultimo_envio_s = 0.0
        # Vigilante: detecta una placa que dejó de mandar micrófono.
        self._ultimo_rx = time.time()
        self._fin_reproduccion = 0.0     # cuándo acaba de sonar lo enviado
        self._ultimo_rearme = 0.0
        self._avisado_mic = False

    async def enviar_json(self, datos: dict) -> None:
        try:
            await self.ws.send(json.dumps(datos, ensure_ascii=False))
        except Exception:
            pass

    # ---------------------------------------------------------------- bucle
    async def run(self) -> None:
        print("[+] ESP32 conectado")
        vigilante = asyncio.create_task(self._vigilar())
        try:
            async for mensaje in self.ws:
                try:
                    if isinstance(mensaje, (bytes, bytearray)):
                        await self._audio(bytes(mensaje))
                    else:
                        await self._control(mensaje)
                except websockets.ConnectionClosed:
                    raise
                except Exception:
                    # Antes cualquier fallo aquí tumbaba la sesión sin avisar y
                    # la placa quedaba "sorda" tras el saludo. Ahora se ve y
                    # se sigue escuchando.
                    print("[!] error procesando audio/control:")
                    traceback.print_exc()
                    self._desactivar()
        except websockets.ConnectionClosed:
            pass
        finally:
            vigilante.cancel()
            if self.turno and not self.turno.done():
                self.turno.cancel()
            print("[-] ESP32 desconectado")

    async def _vigilar(self) -> None:
        """Si la placa no manda micrófono, avisa y le ordena rearmarse."""
        while True:
            await asyncio.sleep(2.0)
            ahora = time.time()
            if self.hablando:
                continue
            if ahora < self._fin_reproduccion + 4.0:
                continue                         # aún suena lo enviado
            if ahora - self._ultimo_rx < 6.0:
                continue
            if ahora - self._ultimo_rearme < 10.0:
                continue
            self._ultimo_rearme = ahora
            print("[!] la placa lleva {:.0f} s sin enviar micrófono: "
                  "le mando 'rearm'".format(ahora - self._ultimo_rx))
            await self.enviar_json({"type": "rearm"})

    async def _control(self, mensaje: str) -> None:
        try:
            datos = json.loads(mensaje)
        except ValueError:
            return
        tipo = datos.get("type")
        if tipo == "hello":
            print("[i] hello rate={}".format(datos.get("rate")))
            self.detector.reset()
            self._desactivar()
            if self.args.greet:
                asyncio.create_task(self._saludar())


    async def _saludar(self) -> None:
        texto = self.settings.greeting_text
        if not texto:
            return
        print("[i] saludo: {}".format(texto))
        self.hablando = True
        try:
            await self.enviar_json({"type": "greeting", "text": texto})
            self._ultimo_envio_s = await self._decir(texto) / float(RATE_IN)
        finally:
            # Sin este turn_end la placa nunca reabre el micrófono: su condición
            # de silencio incluye "queda audio en el buffer", y el buffer solo se
            # limpia al cerrar turno. Fue un fallo real: el saludo dejaba al
            # dispositivo sordo hasta reiniciarlo.
            self.detector.reset()
            await self.enviar_json({"type": "turn_end"})
            self.hablando = False
            self._desactivar()

    # ---------------------------------------------------------------- audio
    def _desactivar(self) -> None:
        """Vuelve a esperar la palabra de activación."""
        self.atento = False
        self._atento_desde = 0.0
        self._avisado_mic = False
        self.detector.reset()
        self._previos.clear()
        if self.wake is not None:
            self.wake.reset()

    def _sembrar(self, bloques: list) -> None:
        """Pasa al detector el audio previo. Si Atlas no tiene seed(), lo
        alimenta bloque a bloque (así no se rompe con otra versión)."""
        self.detector.reset()
        try:
            self.detector.seed(b"".join(bloques))
            return
        except (AttributeError, TypeError) as exc:
            print("[i] detector.seed no disponible ({}); alimento a mano".format(exc))
        self.detector.reset()
        for b in bloques:
            self.detector.feed(b)

    async def _audio(self, chunk: bytes) -> None:
        self._bytes_rx = getattr(self, "_bytes_rx", 0) + len(chunk)
        self._ultimo_rx = time.time()
        if self.args.verbose:
            # Nivel del bloque: distingue "la placa manda silencio" de "manda voz
            # y Vosk no la reconoce". Sin este dato se pierden horas adivinando.
            try:
                m = np.frombuffer(chunk, dtype=np.int16).astype(np.float32)
                nivel = float(np.sqrt(np.mean(m * m))) if m.size else 0.0
            except ValueError:
                nivel = 0.0
            self._pico = max(getattr(self, "_pico", 0.0), nivel)
            ahora = time.time()
            if ahora - getattr(self, "_ult_aviso", 0) >= 5.0 and not self.atento:
                self._ult_aviso = ahora
                print("[dbg] audio {:5.1f} s · nivel max {:5.0f} · vosk {!r}".format(
                    self._bytes_rx / 32000.0,
                    self._pico,
                    (self.wake.ultimo if self.wake else "")[:40]))
                self._pico = 0.0
        if self.hablando:
            return                              # el ESP32 está sonando
        if not self._avisado_mic:
            self._avisado_mic = True
            print("[mic] la placa envía micrófono: escuchando"
                  + (" la palabra «{}»".format(self.args.wake) if self.wake else ""))

        # Puerta de activación: sin la palabra no se procesa nada.
        if self.wake is not None and not self.atento:
            self._previos.append(chunk)
            if not self.wake.feed(chunk):
                return
            print("[w] palabra de activación")
            self.atento = True
            self._atento_desde = time.time()
            # Se siembra el detector con lo ya oído: incluye la palabra y el
            # comienzo de la pregunta, que es justo lo que se perdía antes.
            self._sembrar(list(self._previos))
            self._previos.clear()
            return

        if self.atento and self._atento_desde:
            if time.time() - self._atento_desde > self.args.wake_timeout:
                print("[w] activada pero sin pregunta; vuelvo a esperar")
                self._desactivar()
                return

        evento = self.detector.feed(chunk)
        if evento.kind == self.atlas.SPEECH_START:
            print("[v] voz detectada")
            return
        if evento.kind not in (self.atlas.TURN_READY, self.atlas.OVERFLOW):
            return
        if self.turno and not self.turno.done():
            return
        if evento.kind == self.atlas.OVERFLOW:
            print("[!] turno demasiado largo, se corta")
        segundos = len(evento.utterance) / float(self.settings.bytes_per_second)
        print("[v] turno de {:.2f} s".format(segundos))
        self.turno = asyncio.create_task(self._responder(evento.utterance))

    # ------------------------------------------------------------ respuesta
    def _mensajes(self, texto: str) -> list[dict]:
        limite = max(0, self.settings.history_turns) * 2
        historial = self.historial[-limite:] if limite else []
        return (
            [{"role": "system", "content": self.settings.system_text},
             {"role": "system", "content": self._ahora()}]
            + historial
            + [{"role": "user", "content": texto}]
        )

    @staticmethod
    def _ahora() -> str:
        """Fecha y hora reales del equipo, para que el modelo pueda responder.

        Sin esto, «¿qué hora es?» no tiene respuesta posible: el modelo no tiene
        reloj y contestaba con otra pregunta. Se inyecta en cada turno porque la
        hora cambia y el historial no debe quedarse con la de hace un rato.
        """
        dias = ("lunes", "martes", "miércoles", "jueves", "viernes", "sábado",
                "domingo")
        meses = ("enero", "febrero", "marzo", "abril", "mayo", "junio", "julio",
                 "agosto", "septiembre", "octubre", "noviembre", "diciembre")
        t = time.localtime()
        return ("Datos del equipo (úsalos si preguntan la hora o la fecha): "
                "hoy es {} {} de {} de {}, y son las {:02d}:{:02d}.".format(
                    dias[t.tm_wday], t.tm_mday, meses[t.tm_mon - 1], t.tm_year,
                    t.tm_hour, t.tm_min))

    async def _responder(self, pcm: bytes) -> None:
        self.hablando = True
        inicio = time.perf_counter()
        respuesta = ""
        try:
            texto = await self.client.transcribe(pcm)
            if not texto:
                print("[·] no se entendió el audio")
                return
            print("[u] {}".format(texto))
            await self.enviar_json({"type": "heard", "text": texto})

            splitter = SentenceSplitter()
            muestras = 0
            primer_audio = None
            async for token in self.client.stream_chat(self._mensajes(texto)):
                respuesta += token
                for frase in splitter.push(token):
                    muestras += await self._decir(frase)
                    if primer_audio is None:
                        primer_audio = time.perf_counter() - inicio
            resto = splitter.flush()
            if resto:
                muestras += await self._decir(resto)
                if primer_audio is None:
                    primer_audio = time.perf_counter() - inicio

            if respuesta.strip():
                limpio = self.atlas.to_speech_text(respuesta)
                print("[r] {}".format(limpio[:160]))
                self.historial.append({"role": "user", "content": texto})
                self.historial.append(
                    {"role": "assistant", "content": limpio}
                )
            if muestras:
                self._ultimo_envio_s = muestras / float(RATE_IN)
                print("[a] {:.2f} s de audio · primer audio {:.2f} s · total {:.2f} s"
                      .format(muestras / float(RATE_IN),
                              primer_audio or 0.0, time.perf_counter() - inicio))
            else:
                await self.enviar_json({"type": "error", "msg": "sin audio"})
        except self.atlas.OllamaError as exc:
            print("[!] {}".format(exc))
            await self.enviar_json({"type": "error", "msg": str(exc)[:120]})
        except asyncio.CancelledError:
            raise
        except Exception as exc:                      # una sesión no debe caer
            print("[!] error inesperado: {}".format(exc))
            await self.enviar_json({"type": "error", "msg": "fallo interno"})
        finally:
            self.detector.reset()
            await self.enviar_json({"type": "turn_end"})
            self.hablando = False
            self._desactivar()

    async def _decir(self, frase: str) -> int:
        """Sintetiza una frase con el TTS de Atlas y la manda. Muestras enviadas."""
        limpio = self.atlas.to_speech_text(frase)
        if not limpio:
            return 0
        if self.args.verbose:
            print("[t] {}".format(limpio))
        wav = await self.client.synthesize(limpio)
        pcm, rate, canales = self.atlas.wav_to_pcm(wav)
        if not pcm:
            return 0
        if canales > 1:
            muestras = np.frombuffer(pcm, dtype=np.int16).reshape(-1, canales)
            pcm = muestras[:, 0].tobytes()
        if rate != RATE_TTS:
            print("[!] el TTS devolvió {} Hz (se esperaba {})".format(rate, RATE_TTS))
        datos = self.rs.process(pcm).tobytes()
        total = 0
        for i in range(0, len(datos), FRAME_OUT):
            await self.ws.send(datos[i:i + FRAME_OUT])
            total += len(datos[i:i + FRAME_OUT])
        self._fin_reproduccion = (max(self._fin_reproduccion, time.time())
                                  + (total // 2) / float(RATE_IN))
        return total // 2


# --------------------------------------------------------------------------
#  Arranque
# --------------------------------------------------------------------------
def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="Satélite ESP32 + Atlas local")
    p.add_argument("--atlas-path", default=RUTA_ATLAS_POR_DEFECTO,
                   help="carpeta del proyecto atlas-local-voice")
    p.add_argument("--host", default="0.0.0.0", help="interfaz de escucha")
    p.add_argument("--port", type=int, default=8765, help="puerto WebSocket")
    p.add_argument("--greet", action="store_true", help="saluda al conectar")
    p.add_argument("--wake", default="atlas",
                   help="palabra de activacion ('' para desactivarla)")
    p.add_argument("--vosk-model",
                   default=str(Path(__file__).resolve().parent / "models"
                               / "vosk-model-small-es-0.42"),
                   help="carpeta del modelo de Vosk")
    p.add_argument("--wake-timeout", type=float, default=12.0,
                   help="segundos para decir la pregunta tras la palabra")
    p.add_argument("--vad-silence", type=float, default=None,
                   help="silencio para cerrar turno (por defecto, el de Atlas)")
    p.add_argument("--wake-gain", type=float, default=1.0,
                   help="amplifica el audio que oye Vosk (prueba 2-4 si la "
                        "placa se oye bajo en [dbg] nivel)")
    p.add_argument("--verbose", action="store_true", help="imprime cada frase")
    return p.parse_args()


async def main() -> None:
    args = parse_args()
    atlas = cargar_atlas(args.atlas_path)
    settings = atlas.load_settings()
    client = atlas.VoiceClient(settings)

    try:
        await client.ensure_model()
    except atlas.OllamaError as exc:
        print("[!] {}".format(exc))
        await client.aclose()
        return

    print("Atlas satélite · modelo {} · voz {}".format(settings.model, settings.voice))

    if args.vad_silence:
        settings = replace(settings, vad_silence_s=args.vad_silence)

    wake = None
    if args.wake.strip():
        try:
            wake = WakeWord(Path(args.vosk_model), args.wake,
                            gain=args.wake_gain, verbose=args.verbose)
            print("[w] palabra de activación: «{}» · modelo {}".format(
                args.wake, Path(args.vosk_model).name))
        except RuntimeError as exc:
            print("[!] sin palabra de activación: {}".format(exc))
            print("    Sigo escuchando siempre (como antes).")
    else:
        print("[w] palabra de activación desactivada: escucha permanente")
    print("Escuchando en ws://{}:{}  (Ctrl+C para salir)".format(args.host, args.port))

    async def handler(ws):
        await Session(ws, atlas, settings, client, args, wake).run()

    try:
        async with websockets.serve(handler, args.host, args.port,
                                    max_size=1 << 20, ping_interval=20):
            await asyncio.Future()
    finally:
        await client.aclose()


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\nCerrado.")