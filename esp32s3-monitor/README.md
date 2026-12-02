# ESP32-S3 Monitor + OTA

Panel web en vivo que muestra el estado del chip (temperatura, WiFi, memoria, tiempo encendida y versión de firmware) y permite **actualizar el programa por WiFi (OTA)**, sin cable USB.

## Estructura

```
esp32s3-monitor/
├── esp32s3-monitor.ino   # Firmware
├── secrets.h             # Tus credenciales (NO se versiona)
├── secrets.h.example     # Plantilla
├── .gitignore
├── LICENSE
└── README.md
```

> La carpeta debe llamarse igual que el `.ino`: `esp32s3-monitor`.

## Configuración

1. Abre `secrets.h` y cambia `WIFI_SSID`, `WIFI_PASSWORD`, `WEB_PASS` y `OTA_PASSWORD`.
2. En el Arduino IDE (Herramientas):

| Opción | Valor |
|---|---|
| Placa | ESP32S3 Dev Module |
| Puerto | Tu COM (por ejemplo COM7) |
| USB CDC On Boot | Enabled (USB nativo) |
| Partition Scheme | **Default 4MB with spiffs** (o cualquiera que tenga dos particiones de aplicación; las "No OTA" y "Huge APP" no sirven) |
| PSRAM | Según tu módulo (opcional) |

## Paso 1: primera subida por USB

1. Cierra el Monitor Serie y sube el sketch por cable.
2. Abre el Monitor Serie a 115200. Debes ver:

```
Firmware v1.0.0
Conectando a Familia-ALZATE
.....
Conectado!
Panel: http://192.168.x.x
OTA listo como: esp32s3-monitor
```

3. Abre la IP en el navegador (misma red, `http://`) e ingresa usuario y clave.

## Paso 2: probar el OTA

1. En `esp32s3-monitor.ino`, cambia `#define FW_VERSION "1.0.0"` por `"1.0.1"`.
2. Ve a **Herramientas → Puerto**. Después de unos segundos debe aparecer una sección **Puertos de red** con `esp32s3-monitor at 192.168.x.x`. Selecciónala.
3. Pulsa **Subir**. El IDE pedirá la **clave OTA** (la de `OTA_PASSWORD`).
4. Mientras carga, el LED del GPIO 2 parpadea y el Monitor Serie (si sigue en el puerto USB) muestra el progreso.
5. La placa se reinicia sola. Recarga el panel: la tarjeta **Firmware** debe decir `v1.0.1` y **Encendida hace** vuelve a cero.

## Si el puerto de red no aparece

- El computador y la placa deben estar en la **misma red**, y esta no debe aislar los dispositivos entre sí.
- **Firewall de Windows:** permite al Arduino IDE (y a `mdns`) en redes privadas. Si no, el IDE no ve la placa.
- Espera 10 a 30 segundos tras reiniciar la placa y reinicia el IDE si hace falta.
- Comprueba que el nombre de `OTA_HOSTNAME` no tenga espacios ni caracteres especiales.
- Siempre puedes volver al cable USB: es el método de recuperación.

## Errores OTA frecuentes

| Mensaje | Causa |
|---|---|
| `clave incorrecta` | `OTA_PASSWORD` no coincide con lo que escribiste en el IDE |
| `no pudo iniciar` | Esquema de particiones sin espacio para OTA |
| `fallo de conexion` | Firewall o red que bloquea el puerto 3232 |
| Se queda en "Connecting" | Fallo del puerto de red; prueba por USB |

## Seguridad

- El panel y el OTA van sin cifrar. Úsalos solo en una red local de confianza.
- Cambia las claves por defecto de `secrets.h`.
- No expongas la placa a internet.
- Un OTA sin cifrado ni firma permite que alguien con la clave cargue cualquier programa; protege bien la clave.

## Licencia

MIT. Ver [LICENSE](LICENSE).
