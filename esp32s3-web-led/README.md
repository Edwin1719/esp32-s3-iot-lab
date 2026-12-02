# ESP32-S3 Web LED Control

Servidor web embebido para ESP32-S3 que permite **controlar una salida digital (LED) desde el navegador** del celular o del computador, dentro de la red local. Es una base de referencia para proyectos IoT: monitoreo de sensores, control de relés, paneles locales y prototipos para empresa.

![Plataforma](https://img.shields.io/badge/plataforma-ESP32--S3-blue)
![Framework](https://img.shields.io/badge/framework-Arduino-00979D)
![Licencia](https://img.shields.io/badge/licencia-MIT-green)

---

## Tabla de contenido

1. [Características](#características)
2. [Arquitectura](#arquitectura)
3. [Estructura del repositorio](#estructura-del-repositorio)
4. [Requisitos](#requisitos)
5. [Instalación del entorno](#instalación-del-entorno)
6. [Configuración del Arduino IDE para la placa](#configuración-del-arduino-ide-para-la-placa)
7. [Configuración del hardware](#configuración-del-hardware)
8. [Configuración del proyecto](#configuración-del-proyecto)
9. [Compilar, subir y probar](#compilar-subir-y-probar)
10. [API HTTP](#api-http)
11. [Casos de uso](#casos-de-uso)
12. [Seguridad](#seguridad)
13. [Solución de problemas](#solución-de-problemas)
14. [Hoja de ruta](#hoja-de-ruta)
15. [Licencia](#licencia)

---

## Características

- Conexión a WiFi 2.4 GHz en modo estación (STA).
- Servidor HTTP en el puerto 80 con página adaptada al celular.
- Control de un LED en el GPIO 2 mediante rutas `/on` y `/off`.
- Autenticación HTTP Basic para el panel.
- Credenciales separadas del código (`secrets.h`, excluido de Git).
- Reinicio automático si no logra conectar al WiFi en 30 s, y reconexión automática si la red cae.
- Mensajes de diagnóstico por Monitor Serie a 115200 baudios.

---

## Arquitectura

### Vista general

```
 ┌──────────────┐    WiFi 2.4 GHz     ┌───────────────┐
 │  Celular /   │ ◄─────────────────► │  Router / AP  │
 │  Computador  │      HTTP :80       │   (LAN)       │
 └──────────────┘                     └───────┬───────┘
                                              │ WiFi 2.4 GHz
                                      ┌───────▼────────┐
                                      │   ESP32-S3     │
                                      │ ┌────────────┐ │
                                      │ │ WebServer  │ │
                                      │ │ (puerto 80)│ │
                                      │ └─────┬──────┘ │
                                      │       │ GPIO   │
                                      │ ┌─────▼──────┐ │
                                      │ │ LED GPIO 2 │ │
                                      │ └────────────┘ │
                                      └────────────────┘
```

### Flujo de una petición

1. El navegador pide `http://<IP>/on`.
2. `WebServer` busca la ruta registrada y ejecuta `encender()`.
3. `autorizado()` valida usuario y clave (HTTP Basic). Si fallan, responde `401`.
4. Se escribe `HIGH` en el GPIO 2 y se actualiza la variable de estado `ledEncendido`.
5. El servidor responde `303 See Other` hacia `/`, y el navegador recarga la página con el estado actualizado.

### Componentes del firmware

| Componente | Función |
|---|---|
| `setup()` | Inicia el puerto serie, configura el GPIO, conecta al WiFi y registra las rutas |
| `loop()` | Llama a `server.handleClient()` para atender peticiones |
| `paginaHTML()` | Construye el HTML con el estado actual del LED |
| `autorizado()` | Valida autenticación HTTP Basic |
| `encender()` / `apagar()` | Controlan el GPIO y redirigen a la página principal |
| `noEncontrado()` | Responde `404` para rutas desconocidas |

### Decisiones de diseño

- **`WebServer` síncrono:** simple y suficiente para pocos clientes. Evita `delay()` largos en `loop()`, porque bloquean la atención de peticiones.
- **Rutas con `GET` que cambian estado:** es práctico para un prototipo, pero no es la práctica recomendada en producción (ver [Hoja de ruta](#hoja-de-ruta)).
- **`delay(3000)` al inicio:** con USB nativo, el puerto COM se reconecta tras cada reinicio. La espera evita perder los primeros mensajes.

---

## Estructura del repositorio

```
esp32s3-web-led/
├── esp32s3-web-led.ino   # Firmware principal
├── secrets.h.example     # Plantilla de credenciales (se versiona)
├── secrets.h             # Tus credenciales reales (NO se versiona)
├── .gitignore
├── LICENSE
└── README.md
```

> **Importante:** en Arduino, la carpeta del sketch debe llamarse igual que el archivo `.ino` (aquí, `esp32s3-web-led`).

---

## Requisitos

### Hardware

- Placa con **ESP32-S3** (probado en un ESP32-S3 QFN56 rev. v0.2, con PSRAM de 8 MB, USB-Serial/JTAG).
- Cable USB **de datos** (no solo de carga).
- Red WiFi de **2.4 GHz**.
- Opcional: LED externo + resistencia de 220–330 Ω.

### Software

- [Arduino IDE](https://www.arduino.cc/en/software) 2.x.
- Paquete de placas **esp32 by Espressif Systems** (probado con la serie 3.x).
- Driver USB si Windows no reconoce el puerto (CP210x o CH340 según tu placa).

---

## Instalación del entorno

1. Instala **Arduino IDE 2.x**.
2. Abre **Archivo → Preferencias** y en *Gestor de URLs Adicionales de Tarjetas* agrega:

   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
3. Ve a **Herramientas → Placa → Gestor de tarjetas**, busca **esp32** (autor *Espressif Systems*) e instálalo. La primera instalación descarga varios cientos de MB.
4. Clona o descarga este repositorio y abre `esp32s3-web-led.ino`.

No se necesitan librerías adicionales: `WiFi.h` y `WebServer.h` vienen incluidas en el core de ESP32.

---

## Configuración del Arduino IDE para la placa

En el menú **Herramientas**:

| Opción | Valor |
|---|---|
| Placa | **ESP32S3 Dev Module** |
| Puerto | El COM de tu placa (por ejemplo `COM7`) |
| USB CDC On Boot | **Enabled** (si usas el conector USB nativo) |
| USB Mode | Hardware CDC and JTAG |
| Upload Mode | UART0 / Hardware CDC |
| Flash Size | Según tu módulo (ver nota) |
| PSRAM | Según tu módulo (ver nota) |
| Upload Speed | 921600 (baja a 115200 si hay errores de subida) |

**Notas:**

- **USB CDC On Boot** depende del conector usado. En el hardware probado, el log de esptool mostró `USB mode: USB-Serial/JTAG`, por lo que `Serial` sale por USB nativo y requiere *Enabled*. Si usas un conector con conversor UART (CP210x/CH340), usa *Disabled*.
- **Flash y PSRAM:** consulta la serigrafía o la hoja de datos de tu módulo (por ejemplo, N8R8 = 8 MB de flash y 8 MB de PSRAM). Una configuración errónea puede impedir que arranque.
- Cambiar opciones del menú Herramientas obliga a **recompilar el core completo**, lo que tarda unos minutos.

### Monitor Serie

- Velocidad: **115200 baud**.
- Cierra el Monitor Serie antes de subir un sketch, para evitar el error "Acceso denegado" en el COM.
- Trabaja con **una sola ventana** del IDE abierta.

---

## Configuración del hardware

### Pines usados

| Función | GPIO | Notas |
|---|---|---|
| LED simple | **2** | LED integrado en esta placa |
| LED RGB (no usado) | 48 | Se controla con `rgbLedWrite()` / `neopixelWrite()` |
| Botón BOOT | 0 | Pin de arranque |
| UART0 TX / RX | 43 / 44 | Serie por defecto |
| I2C SDA / SCL | 8 / 9 | Para sensores futuros |
| SPI SS / MOSI / MISO / SCK | 10 / 11 / 13 / 12 | |

> Los pines de LED pueden variar según el fabricante. Verifica el tuyo con el esquema de la placa o con un sketch de prueba.

### Pines a evitar en el ESP32-S3

| GPIO | Motivo |
|---|---|
| 0, 3, 45, 46 | Pines de *strapping* (definen el modo de arranque) |
| 19, 20 | USB nativo: usarlos desconecta el puerto USB |
| 26 a 32 | Conectados a la memoria flash |
| 33 a 37 | Ocupados por la PSRAM en módulos con PSRAM octal (N8R8, N16R8) |
| 43, 44 | UART0 (consola serie) |

### Reglas eléctricas

- Los pines trabajan a **3.3 V**. Nunca apliques 5 V directamente.
- Corriente máxima recomendada por GPIO: unos 20 mA. Para cargas mayores, usa transistor o módulo de relé.
- Para **110/220 V** usa módulos de relé aislados y certificados, y haz la instalación con un electricista.
- Alimenta con una fuente estable: muchas desconexiones de WiFi se deben a alimentación deficiente.

### Conexión de un LED externo (opcional)

```
GPIO 4 ──[ 220 Ω ]──►|── GND
                    LED
```

Para usarlo, cambia `LED_PIN` a `4`.

---

## Configuración del proyecto

1. Copia la plantilla de credenciales:

   ```bash
   cp secrets.h.example secrets.h
   ```
   (En Windows: duplica el archivo y renómbralo a `secrets.h`.)

2. Edita `secrets.h`:

   ```cpp
   #define WIFI_SSID     "NOMBRE_DE_TU_RED"
   #define WIFI_PASSWORD "CLAVE_DE_TU_RED"
   #define WEB_USER      "admin"
   #define WEB_PASS      "una-clave-segura"
   ```

3. **El nombre de la red debe ser idéntico**: mayúsculas, guiones y espacios. Un solo carácter distinto produce intentos de conexión interminables. Puedes copiar el nombre exacto de la lista que imprime un escaneo WiFi.

---

## Compilar, subir y probar

1. Selecciona placa y puerto (ver tabla de configuración).
2. Pulsa **Verificar** (✓). La primera compilación tarda 1 a 3 minutos.
3. Pulsa **Subir** (→). Al terminar verás `Hard resetting via RTS pin...`.
4. Abre el **Monitor Serie** a 115200. Si el puerto se desconectó, espera unos segundos y reselecciona el COM.
5. Debes ver:

   ```
   Conectando a TuRed
   ............
   Conectado!
   Abre en el navegador: http://192.168.x.x
   ```
6. Desde un dispositivo en la **misma red**, abre esa IP con `http://` (no `https://`).
7. Ingresa usuario y clave definidos en `secrets.h`, y prueba **Encender** y **Apagar**.

La IP la asigna el router por DHCP y puede cambiar. Para fijarla, usa una **reserva DHCP** en el router.

---

## API HTTP

| Método | Ruta | Descripción | Respuesta |
|---|---|---|---|
| GET | `/` | Página de control | `200 text/html` |
| GET | `/on` | Enciende el LED | `303` → `/` |
| GET | `/off` | Apaga el LED | `303` → `/` |
| GET | otra | Ruta inexistente | `404` |

Todas las rutas válidas requieren autenticación HTTP Basic (`401` si falla).

Ejemplo con `curl`:

```bash
curl -u admin:tu-clave http://192.168.x.x/on
```

---

## Casos de uso

Este proyecto es la base para ampliar a:

| Caso | Sensores / actuadores | Descripción |
|---|---|---|
| Cámaras de frío y bodegas | DS18B20, DHT22, BME280 | Vigilar temperatura y humedad, con alerta al superar un límite |
| Consumo de energía | PZEM-004T, SCT-013 | Medir consumo por máquina o área |
| Nivel de tanques | JSN-SR04T (ultrasónico) | Avisar antes de que se agote agua o combustible |
| Mantenimiento predictivo | MPU6050, sensor de temperatura | Detectar vibración o calentamiento anormal |
| Control de acceso | RC522 (RFID) + relé | Abrir cerraduras y registrar asistencia |
| Iluminación y climatización | PIR + relés | Apagar equipos cuando no hay presencia |
| Control de aforo | Sensores infrarrojos | Contar entradas y salidas |
| Tableros andon | Pulsadores + LED | Alertas de línea de producción |
| Agricultura | Humedad de suelo + electroválvula | Riego automático |

---

## Seguridad

Este proyecto es un **prototipo para red local**. Antes de usarlo en producción:

- La autenticación HTTP Basic **viaja sin cifrar** por HTTP. Cualquiera en la red con un analizador de tráfico puede ver la clave.
- **Nunca expongas la placa directamente a internet** (por ejemplo, con redirección de puertos).
- Cambia las credenciales por defecto de `secrets.h`.
- Usa una **red separada (VLAN o red de invitados con aislamiento)** para dispositivos IoT.
- Si has subido `secrets.h` a Git por error, **cambia la clave del WiFi**: borrar el archivo después no elimina el historial.
- Las rutas `/on` y `/off` usan `GET`, así que un enlace malicioso podría activarlas. En producción usa `POST` con token.

---

## Solución de problemas

| Síntoma | Causa probable | Solución |
|---|---|---|
| `This chip is ESP32-S3, not ESP32` | Placa mal seleccionada | Elegir **ESP32S3 Dev Module** |
| `Could not open COM7 ... Acceso denegado` | Otro programa o ventana usa el puerto | Cerrar Monitor Serie y ventanas duplicadas del IDE; reconectar el cable |
| Monitor Serie vacío | USB CDC On Boot incorrecto, o el mensaje salió antes de abrir el monitor | Usar *Enabled* con USB nativo; mantener `delay(3000)` y volver a subir |
| `Not connected: select a board and a port` tras RESET | El USB nativo se reconecta | Esperar unos segundos, reabrir el Monitor Serie o reseleccionar el puerto |
| Solo salen puntos al conectar | Nombre o clave de WiFi incorrectos, o red de 5 GHz | Verificar `secrets.h`; el ESP32 solo usa 2.4 GHz |
| Los puntos no aparecen en el monitor | Marca de hora activada (solo muestra líneas completas) | Desactivar la marca de hora |
| La página no carga | Dispositivo en otra red o datos móviles | Conectar a la misma WiFi; usar `http://` |
| "Building sketch" interminable | Antivirus, caché o poco espacio en disco | Excluir las carpetas de Arduino del antivirus; limpiar `%LOCALAPPDATA%\arduino\sketches` |
| No sube el programa | Placa fuera de modo bootloader | Mantener **BOOT**, pulsar **RESET**, soltar ambos y reintentar |
| `WL_DISCONNECTED` (estado 6) | Nombre/clave erróneos o red no visible | Escanear redes y copiar el nombre exacto |

### Diagnóstico de WiFi

Para listar las redes visibles y confirmar el nombre exacto:

```cpp
#include <WiFi.h>

void setup() {
  Serial.begin(115200);
  delay(3000);
  WiFi.mode(WIFI_STA);
  int n = WiFi.scanNetworks();
  for (int i = 0; i < n; i++) {
    Serial.printf("%d: %s (%d dBm)\n", i + 1, WiFi.SSID(i).c_str(), WiFi.RSSI(i));
  }
}

void loop() {}
```

---

## Hoja de ruta

- [ ] Reemplazar rutas `GET` por `POST` con token anti-CSRF.
- [ ] Control del LED RGB (GPIO 48) con selector de color.
- [ ] Lectura de sensores (DS18B20 / BME280) y gráfico en la página.
- [ ] Alertas por Telegram o correo.
- [ ] Publicación de datos por **MQTT** a un servidor central (Node-RED, Grafana, Home Assistant).
- [ ] Actualización inalámbrica (**OTA**) con `ArduinoOTA`.
- [ ] Modo punto de acceso (AP) como respaldo para configurar el WiFi.
- [ ] Watchdog y manejo avanzado de reconexión.
- [ ] HTTPS o proxy inverso con TLS.
- [ ] Guardar configuración en memoria flash con `Preferences`.

---

## Licencia

Distribuido bajo la licencia **MIT**. Consulta el archivo [LICENSE](LICENSE) para más detalles.
