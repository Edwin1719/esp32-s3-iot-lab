# Guía — `web_camara`

> Cómo se construyó, cómo funciona y cómo explicarlo. Si solo tienes 10 minutos, lee las secciones
> 1, 2 y 8.

---

## 1. En una frase

El ESP32‑S3 lee la cámara OV2640 y la sirve por Wi‑Fi como **vídeo en vivo (MJPEG)**, foto bajo
demanda y estado del equipo, en una página web propia.

---

## 2. Explícalo en 2 minutos (sin tecnicismos)

> "La cámara entrega imágenes en formato JPEG. El ESP32 las recibe por un bus paralelo, las guarda
> en su memoria externa (PSRAM) y las publica por Wi‑Fi.
>
> Cuando abres su página, el navegador pide el vídeo y el ESP32 le va enviando fotos una detrás de
> otra, muy rápido. El navegador las muestra en el mismo hueco, y eso parece vídeo. Esa técnica se
> llama **MJPEG**.
>
> También tiene una dirección para pedir **una sola foto** y otra que devuelve el **estado** del
> equipo. Si no le configuras tu red, crea la suya propia para que puedas verlo desde el móvil sin
> tocar nada."

---

## 3. Los conceptos que necesitas

| Concepto | Qué es | En este proyecto |
|---|---|---|
| **DVP** | Bus paralelo de cámara (8 datos + señales de sincronía) | D0–D7, VSYNC, HREF, PCLK |
| **SCCB** | Bus de control parecido a I²C | SDA 4 / SCL 5, cámara en `0x30` |
| **XCLK** | Reloj que el ESP32 genera para el sensor | GPIO 15, 20 MHz |
| **JPEG** | Imagen comprimida que produce el sensor | ~15 KB a 640×480 |
| **PSRAM** | RAM externa de 8 MB | Guarda los fotogramas |
| **Framebuffer** | Buffer con un fotograma | `fb_count = 2` |
| **MJPEG** | Secuencia de JPEG por HTTP | `/stream` |
| **multipart/x-mixed-replace** | El navegador reemplaza cada parte | Lo que hace el vídeo |

---

## 4. Cómo está construido

Cuatro módulos, cada uno con una responsabilidad:

```
main.c    orquesta: NVS → cámara → Wi‑Fi → servidor
camera.c  driver esp32-camera, pinout verificado, VGA JPEG en PSRAM
wifi.c    STA con reintentos; si falla o no hay credenciales → AP
web.c     servidor HTTP: /, /stream, /capture, /status
```

### Rutas

| Ruta | Respuesta |
|---|---|
| `/` | Página con el vídeo y las tarjetas de estado |
| `/stream` | MJPEG continuo |
| `/capture` | Una foto JPEG |
| `/status` | JSON: sensor, IP, RSSI, heap, PSRAM, uptime |

---

## 5. Cómo se construyó (la historia real)

1. **Primer intento**: usé un mapa de pines sacado del firmware del kit. La cámara respondió
   `Detected camera not supported` (`0x106`): el sensor no contestaba.
2. **Escaneo I²C**: en GPIO **4/5** aparecieron *pull‑ups* (SDA=1, SCL=1) y en 1/2 no. Eso delató
   dónde estaba el bus de control de la cámara.
3. **Pinout correcto**: resultó ser el estándar **ESP32‑S3‑EYE** — XCLK 15, SCCB 4/5, datos
   11/9/8/10/12/18/17/16, VSYNC 6, HREF 7, PCLK 13.
4. **Detección**: `Camera PID=0x26` → OV2640, y 5 fotogramas de 320×240 capturados.
5. **Proyecto web**: módulos de cámara, Wi‑Fi y servidor HTTP; VGA con dos búferes en PSRAM.
6. **Corrección**: `/status` reiniciaba el equipo en modo AP porque llamaba a una función de modo
   STA; se protegió con `if (!wifi_is_ap())`.

> **Lección**: el pinout documentado no era el real. La evidencia eléctrica (las pull‑ups) valió
> más que cualquier suposición.

---

## 6. Cómo funciona por dentro

### Arranque

```
NVS → camera_init() → wifi_start() → web_start()
```

- `camera_init()`: configura XCLK, SCCB y DVP; reserva **2 búferes en PSRAM**.
- `wifi_start()`: si hay credenciales intenta STA 15 s; si no, crea el AP `ESP32-CAM`.
- `web_start()`: arranca `esp_http_server` en el puerto 80 y registra las rutas.

### El vídeo, paso a paso

```
Navegador ──GET /stream──► servidor
                            ├─ tipo: multipart/x-mixed-replace
                            └─ bucle:
                                 fb = esp_camera_fb_get()   ← fotograma nuevo
                                 enviar "--frame" + cabeceras + JPEG + CRLF
                                 esp_camera_fb_return(fb)   ← liberar
                            (hasta que el cliente se desconecta)
```

El navegador recibe partes y **reemplaza** la imagen en el `<img>`. Eso es el "vídeo".

### La foto

```
GET /capture → fb_get() → responder image/jpeg → fb_return()
```

### El estado

`/status` arma un JSON con `snprintf`: sensor, IP, RSSI (solo en STA), heap, PSRAM y uptime.

---

## 7. Decisiones de diseño y por qué

| Decisión | Motivo |
|---|---|
| **MJPEG** en vez de WebSocket | Funciona con `<img>` en cualquier navegador, sin JavaScript |
| **`fb_count = 2`** | Mientras uno se envía, el otro se llena |
| Búferes en **PSRAM** | VGA ocupa mucho; la RAM interna es escasa |
| **`grab_mode = LATEST`** | Siempre el fotograma más reciente, sin colas viejas |
| VGA + calidad 12 | Equilibrio detalle/ancho de banda (~70 KB/s) |
| **AP de respaldo** | Funciona sin configurar nada |
| `Connection: close` en `/capture` | Evitar conexiones colgadas |
| Proteger la llamada STA en `/status` | Evitar el reinicio en modo AP |

---

## 8. Demuéstralo en 3 minutos

1. USB y monitor serie → `sensor: OV2640`, `AP listo: http://192.168.4.1`.
2. Móvil → Wi‑Fi `ESP32-CAM` → clave `cam12345`.
3. Navegador → `http://192.168.4.1` → vídeo en vivo y tarjetas.
4. `http://192.168.4.1/capture` → foto.
5. `http://192.168.4.1/status` → JSON.
6. PC: `curl -m 3 -o NUL -w "%{size_download}" http://192.168.4.1/stream` → ~211 KB en 3 s.

---

## 9. Preguntas que te pueden hacer

| Pregunta | Respuesta corta |
|---|---|
| ¿Por qué falló el primer pinout? | El mapa documentado no correspondía al módulo; las pull‑ups en GPIO 4/5 revelaron el bus real. |
| ¿Cómo hay vídeo sin plugin? | MJPEG: el navegador reemplaza cada JPEG dentro del `<img>`. |
| ¿Por qué PSRAM? | Los fotogramas VGA no caben bien en la RAM interna. |
| ¿Cuántos FPS? | ~10 a VGA, según luz y Wi‑Fi; medido ~70 KB/s. |
| ¿Por qué dos búferes? | Uno se llena mientras el otro se transmite. |
| ¿Por qué no RTSP? | El ESP32 no tiene la pila/CPU para RTSP; MJPEG es simple y suficiente. |
| ¿Varios clientes? | Cada stream ocupa una conexión; 2–3 como máximo por ancho de banda. |
| ¿Es seguro? | No: sin autenticación ni HTTPS. Solo laboratorio. |
| ¿Qué pasa si cae el Wi‑Fi? | Reintenta; si no consigue IP en 15 s, crea su AP. |
| ¿Y si el móvil no conecta? | Datos móviles activos o el navegador forzando HTTPS. |

---

## 10. Lo que NO hace

- No graba en almacenamiento.
- No detecta movimiento ni personas (son los retos siguientes).
- No tiene autenticación ni cifrado.
- No transmite audio.

---

## 11. Mejoras futuras

| Mejora | Aporta | Dificultad |
|---|---|---|
| **Detección de movimiento** (Reto 1) | Alertas sin nube | ★★ |
| **Producto anómalo** (Reto 2) | Control de calidad | ★★★ |
| **Mantenimiento preventivo** (Reto 3) | Detectar fugas/desgaste | ★★★ |
| **Caras** (Reto 4) | Control de acceso | ★★★★★ |
| Usuario y contraseña | Seguridad básica | ★ |
| HTTPS | Tráfico cifrado | ★★★ |
| mDNS (`esp32cam.local`) | No memorizar IP | ★ |
| Almacenamiento (SPIFFS) | Timelapse y eventos | ★★ |
| MQTT | Integración con paneles | ★★ |
| OTA | Actualizar sin cable | ★★★ |
| Ethernet / 4G | Larga distancia | ★★★★ |

---

## 12. Glosario

- **DVP**: bus paralelo de la cámara.
- **SCCB**: bus de control del sensor (como I²C).
- **XCLK**: reloj del sensor generado por el ESP32.
- **Framebuffer**: buffer con un fotograma.
- **MJPEG**: vídeo a base de JPEG consecutivos.
- **PSRAM**: RAM externa.
- **STA / AP**: modo cliente / modo red propia.
