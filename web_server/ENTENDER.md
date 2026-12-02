# Entender `web_server` (para explicarlo)

> Guía corta para **entender y defender** el proyecto. El paso a paso de montaje está en
> [`GUIA.md`](GUIA.md). Si solo tienes 10 minutos, lee esto.

---

## 1. En una frase

El ESP32‑S3 crea su propia red Wi‑Fi y sirve una página web con el estado de la placa, que además
permite reiniciarla desde el móvil.

---

## 2. Explícalo en 2 minutos (sin tecnicismos)

> "El ESP32 es un chip con Wi‑Fi. Le programé dos cosas: que **cree una red Wi‑Fi propia**, como un
> router pequeño, y que **responda páginas web**.
>
> Te conectas a esa red, abres su dirección y el chip te devuelve una página con sus datos: memoria
> libre, tiempo encendido, dispositivos conectados. La página se actualiza sola cada 2 segundos
> pidiendo los datos en un formato ligero llamado JSON, y tiene un botón que reinicia el chip.
>
> No necesita internet ni router: el chip es la red y el servidor a la vez."

---

## 3. Los cinco conceptos

| Concepto | Qué es |
|---|---|
| **AP** | Red Wi‑Fi que crea el propio dispositivo (`ESP32-S3-LAB`) |
| **IP + DHCP** | Dirección del equipo (`192.168.4.1`) y reparto automático a los clientes |
| **HTTP** | Protocolo petición → respuesta (`GET /api/status`) |
| **JSON** | Texto con datos en pares clave/valor |
| **PROGMEM** | Guardar datos en flash en vez de en RAM |

---

## 4. Cómo se construyó (resumen)

1. **Placa sola**: Arduino core esp32 3.3.11, placa ESP32S3 Dev Module, 16 MB.
2. **Red**: `WiFi.softAP("ESP32-S3-LAB", "lab12345")` crea el AP en `192.168.4.1`.
3. **Servidor**: `WebServer server(80)` y una ruta por función.
4. **Página**: HTML en flash (`PROGMEM`) que pide los datos con `fetch()` cada 2 s.
5. **Datos**: JSON generado con `snprintf` en un buffer fijo (sin `String`).
6. **Reinicio**: ruta que responde, cierra la conexión y llama a `ESP.restart()`.

El detalle de cada paso está en [`GUIA.md`](GUIA.md).

---

## 5. Cómo funciona por dentro

```
Móvil ──GET /──────────────► handleRoot()  ── envía el HTML de flash
Móvil ──GET /api/status────► handleStatus() ─ snprintf(JSON) ─ envía 200
Móvil ──GET /api/reboot────► handleReboot() ─ responde ─ cierra ─ reinicia
```

- `setup()`: puerto serie → AP → rutas → `server.begin()`.
- `loop()`: `server.handleClient()` sin parar + un log cada 5 s.
- **Nunca hay `delay()`**: si lo hubiera, el servidor dejaría de atender.

---

## 6. Decisiones de diseño y su porqué

| Decisión | Motivo |
|---|---|
| HTML en **PROGMEM** + `send_P()` | No gasta RAM en cada visita |
| JSON con **`snprintf`** | Evita `String` y la fragmentación del heap |
| Rutas con **`HTTP_GET`** explícito | No aceptar métodos que no tocan |
| `WiFi.persistent(false)` | No escribir la flash en cada arranque |
| Cerrar la conexión antes de reiniciar | Que la respuesta llegue al móvil |
| Clave de 8+ caracteres | Requisito de WPA2 |

---

## 7. Demuéstralo en 3 minutos

1. USB y monitor serie → `AP: ESP32-S3-LAB`, `URL: http://192.168.4.1`.
2. Móvil → Wi‑Fi `ESP32-S3-LAB` → clave `lab12345`.
3. Navegador → `http://192.168.4.1` → seis tarjetas en vivo.
4. Pulsa **"Reiniciar placa"** → la página se atenúa y el chip reinicia.
5. PC → `curl http://192.168.4.1/api/status`.

---

## 8. Preguntas que te pueden hacer

| Pregunta | Respuesta corta |
|---|---|
| ¿Por qué AP y no router? | No depende de credenciales externas; funciona en cualquier sitio. En producción sería STA. |
| ¿Cuántos clientes? | Hasta 4 por defecto; atiende una petición a la vez, en milisegundos. |
| ¿Por qué el reinicio es GET? | Comodidad de demo; lo correcto es POST porque cambia estado. |
| ¿Es seguro? | No: sin usuario, HTTP plano y clave fija. Es de laboratorio. |
| ¿Qué es PROGMEM? | Guardar datos en flash en vez de RAM. |
| ¿Por qué `snprintf` y no `String`? | `String` fragmenta el heap; `snprintf` usa un buffer fijo. |
| ¿Qué mide el heap libre? | La RAM disponible para datos dinámicos. |
| ¿Por qué 1,2 s en `setup`? | Esperar al USB para no perder los primeros mensajes. |
| ¿Qué pasa si el cliente corta? | Se descarta la petición y el servidor sigue. |

---

## 9. Lo que NO hace

- No se conecta a internet ni a tu router.
- No tiene autenticación ni cifrado.
- No guarda datos: todo se pierde al reiniciar.

---

## 10. Mejoras futuras

| Mejora | Aporta | Dificultad |
|---|---|---|
| POST para el reinicio | Corrección y seguridad | ★ |
| Usuario y contraseña | Control de acceso | ★ |
| Modo STA + portal de configuración | Conectarlo a tu red | ★★★ |
| mDNS (`esp32.local`) | No memorizar IPs | ★ |
| WebSocket en vez de polling | Datos en vivo sin pedir cada 2 s | ★★★ |
| Configuración en NVS | Conservar ajustes | ★★ |
| OTA | Actualizar sin cable | ★★★ |
| HTTPS | Tráfico cifrado | ★★★ |
| Endpoints de GPIO/sensores | Panel de control | ★★ |

---

## 11. Glosario

- **AP**: red Wi‑Fi creada por el dispositivo.
- **STA**: modo cliente (conectarse a un router).
- **DHCP**: reparto automático de direcciones IP.
- **Endpoint**: cada ruta del servidor.
- **Heap**: memoria dinámica.
- **PROGMEM**: datos guardados en flash.
