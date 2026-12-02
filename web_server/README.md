# 01 — Servidor Wi-Fi

Convierte el ESP32‑S3 en un **punto de acceso con servidor web**: te conectas con el móvil
y ves el estado del chip en tiempo real, sin router ni internet.

> **Proyecto de placa base.** No usa pantalla, audio, cámara ni botones: funciona en cualquier
> ESP32‑S3, tenga o no la shield del kit. Los periféricos viven en proyectos independientes.

## Qué hace

- Crea la red **`ESP32-S3-LAB`** (contraseña `lab12345`).
- Sirve una página en **`http://192.168.4.1`** que se actualiza sola cada 2 s.
- Expone una **API JSON** en `/api/status`.
- Permite **reiniciar** la placa desde el navegador.

## Cómo usarlo

1. Compila y sube:

   ```powershell
   cd ESP32-S3
   .\tools\build_upload.ps1 -Project web_server -Upload -Port COM7
   ```

2. Pulsa **RESET** si no arranca solo.
3. En el móvil, conéctate a **`ESP32-S3-LAB`** con la clave `lab12345`.
4. Abre **`http://192.168.4.1`**.

## Endpoints

| Ruta | Respuesta |
|---|---|
| `GET /` | Página de estado (HTML + JS) |
| `GET /api/status` | JSON con chip, heap, uptime, clientes, IP, MAC |
| `GET /api/reboot` | Reinicia el ESP32 |

Ejemplo de `/api/status`:

```json
{"chip":"ESP32-S3","rev":2,"cores":2,"flash_mb":16,"psram":0,
 "heap":261168,"uptime_s":42,"clients":1,
 "ip":"192.168.4.1","mac":"32:30:F9:19:09:28"}
```

## Qué estás aprendiendo

- **Modo AP**: el ESP32 crea su propia red (no necesita router).
- **Servidor HTTP**: rutas, códigos de estado, `Content-Type`.
- **HTML + JS en el microcontrolador**: `fetch` cada 2 s sin recargar.
- **API JSON**: el mismo patrón que usan los servicios IoT reales.
- **Recursos**: `ESP.getFreeHeap()` es el termómetro de memoria del sistema.

## Pruebas sugeridas

1. Abre la página desde dos dispositivos a la vez y observa el contador de clientes.
2. Consulta `/api/status` desde el navegador y desde `curl`:
   ```powershell
   curl http://192.168.4.1/api/status
   ```
3. Pulsa *Reiniciar placa* y verifica que el uptime vuelve a 0.
4. Cambia el nombre de la red y el color del CSS.

## Notas

- **PSRAM deshabilitada** a propósito: la de esta unidad no inicializa.
- Máximo práctico de clientes del AP: 4 (parámetro de `WiFi.softAP`).
- El AP no tiene internet: es una red local de laboratorio.

## Siguiente paso

Proyecto de pantalla (pendiente): encender la ST7789 y dibujar el estado en ella, en lugar de
depender del navegador.
