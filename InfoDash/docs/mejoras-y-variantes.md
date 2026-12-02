# Mejoras, variantes y casos de uso

Qué se puede mejorar, en qué otras formas se puede montar y para qué sirve.

---

## Mejoras

Ordenadas por relación valor / esfuerzo.

### 1. Marcar los datos viejos en pantalla ⭐

**Ahora:** si una API falla, el tema muestra lo último que tenía sin avisar.
**Problema:** un dato de hace tres horas parece actual.

```cpp
// en cada tema, al dibujar
if (millis() - ultimoMs > intervalo * 2) {
  p.setTextColor(C_ALERTA);
  p.setCursor(10, PANTALLA_ALTO - 54);
  p.print(F("dato antiguo"));
}
```

**Esfuerzo:** 20 minutos por tema. **Valor:** alto — es la diferencia entre un panel
fiable y uno que miente.

### 2. Guardar el último dato válido en NVS ⭐

Si se va la luz o se reinicia la placa, el panel arranca vacío hasta que llega la primera
respuesta. Guardando los valores en `Preferences` (NVS), al arrancar muestra lo último
conocido marcado como antiguo.

**Esfuerzo:** media tarde. **Valor:** alto si el panel vive en un sitio con cortes.

### 3. Brillo según la hora

`BLK` (GPIO42) admite PWM:

```cpp
ledcSetup(0, 5000, 8);
ledcAttachPin(42, 0);
ledcWrite(0, horaEntre(7,20) ? 255 : 60);   // de día fuerte, de noche tenue
```

**Esfuerzo:** 1 hora. **Valor:** medio — de noche el panel encandila.

### 4. Validar los certificados TLS

`setInsecure()` acepta cualquier certificado. Cargando la raíz de cada API:

```cpp
static const char* CA_OPEN_METEO = \
  "-----BEGIN CERTIFICATE-----\n...";
tls.setCACert(CA_OPEN_METEO);
```

**Esfuerzo:** 1 tarde (hay que conseguir y mantener 4–5 certificados).
**Valor:** alto si el panel muestra información sensible para decisiones.

### 5. Portal de configuración WiFi

Con `WiFiManager`, si no conecta levanta un AP para meter la clave desde el móvil, sin
recompilar.

**Esfuerzo:** media tarde. **Valor:** alto si el panel se va a mover de red o se regala.

### 6. Iconos meteorológicos

Ahora el clima se describe con texto (`chubascos`). Con bitmaps de 32×32 para los ~15
códigos WMO, el panel gana mucho visualmente.

**Esfuerzo:** 1 tarde (dibujar los iconos es lo que lleva tiempo).
**Valor:** alto estético.

### 7. Pronóstico de 3 días

Open-Meteo ya devuelve `forecast_days=3`. Sería una página más del tema de clima.

**Esfuerzo:** 1 hora (los datos ya vienen si se amplía `forecast_days`).
**Valor:** medio.

### 8. Actualización OTA

Compilar, subir por WiFi desde el navegador, sin cable.

**Esfuerzo:** 1 tarde. **Valor:** medio — útil si el panel queda colgado en una pared.

### 9. Anti burn-in

Cada hora, desplazar todo el contenido unos píxeles para que no se marque el mismo texto.

**Esfuerzo:** 2 horas. **Valor:** bajo en LCD (el burn-in es problema de OLED).

### 10. Publicar por MQTT

Que el panel **también** publique lo que recibe, para integrarlo en Home Assistant.

**Esfuerzo:** media tarde. **Valor:** alto si ya tienes domótica.

### 11. Añadir un sensor local

Un BME280 por I²C (~5 USD) para mostrar temperatura y humedad **de la habitación** al lado
de las del clima de la ciudad. La comparación es interesante y el sensor es barato.

**Esfuerzo:** 1 tarde. **Valor:** alto — convierte el panel en estación real.

---

## Variantes

El mismo código sirve para varios productos cambiando qué temas están activos.

### A. Estación meteorológica

Solo el tema de clima, con pronóstico de 3 días e iconos.

```cpp
static Tema *const temas[] = { &gClima };
```

Útil en una cocina, un invernadero o una finca.

### B. Cartel de tasas de cambio ⭐

Solo economía, sin rotación, con los valores en grande.

```
   DÓLAR        3.462
   EURO         3.776
   BITCOIN    211,9 M
```

Es exactamente lo que necesita una **casa de cambio** o una oficina que maneje divisas.
El panel cuesta menos de 30 USD y se actualiza solo.

### C. Ticker de noticias

Solo noticias, con más titulares y más feeds (economía, Colombia, tecnología).

Útil en una recepción o sala de espera.

### D. Panel domótico (MQTT)

Sustituir las APIs por suscripción a un broker. Requiere otro enfoque: `PubSubClient` en
lugar de `redGet`, y dibujar al recibir mensaje.

**Caso:** mostrar temperatura, estado de luces o consumo eléctrico de la casa.

### E. Reloj de palabras

Sin APIs de datos: hora por NTP y frases en español.

```
      SON LAS
      TRES Y
      VEINTE
```

**Esfuerzo:** 1 tarde sobre esta base. **Valor:** decorativo, muy vendible como objeto.

### F. Monitor de calidad del aire

Solo el endpoint de aire, con PM2.5, PM10 y EAQI en grande, y un histórico de las últimas
24 h dibujado como gráfica.

**Caso:** ciudad con problemas de aire, o interior de una fábrica.

### G. Estado de servicios

Cambiar las APIs por URLs propias (`https://miservidor/health`) y mostrar verde/rojo.

**Caso:** quien administra servidores y quiere ver de un vistazo si algo cayó.

### H. Cartelera de precios

Un CSV alojado en cualquier sitio, o un Google Sheets publicado, con los precios de un
negocio. El panel lo lee cada hora y los muestra.

**Caso:** panadería, ferretería, menú del día.

---

## Casos de uso concretos

| Puesto | Qué temas | Por qué |
|---|---|---|
| **Escritorio personal** | los tres | información de un vistazo sin mirar el móvil |
| **Casa de cambio** | economía | tasas actualizadas sin intervención |
| **Recepción / consultorio** | clima + noticias | entretiene y ambienta |
| **Aula de tecnología** | los tres | enseña HTTP, JSON, TLS, SPI y UI en un solo proyecto |
| **Cocina** | clima | qué ponerse, si va a llover |
| **Finca / invernadero** | clima + aire | temperatura, humedad, calidad del aire |
| **Oficina de importaciones** | economía | TRM y euro son el negocio |
| **Regalo** | los tres | objeto útil, no un cacharro |

---

## Riesgos de mantenimiento

| Riesgo | Probabilidad | Mitigación |
|---|---|---|
| **Yahoo cambia o bloquea** | media | usar PAXG para el oro; Brent y café se pierden |
| El RSS cambia de formato | baja | cambiar la URL del feed |
| CoinGecko limita el acceso | media | bajar la frecuencia a 30 min |
| Open-Meteo pide clave | muy baja | es su modelo de negocio actual: abierto |
| datos.gov.co cambia el dataset | baja | el `resource id` es estable desde años |
| La pantalla se quema | muy baja | es LCD, no OLED |

### Qué revisar si deja de funcionar

1. **Monitor serie a 115200.** Casi todo se diagnostica ahí.
2. `[red] HTTP xxx` → la API cambió o bloqueó.
3. `[tema] actualizando` en bucle → el parseo falló (revisar el JSON con `curl`).
4. `WiFi NO conectado` → credenciales o red de 5 GHz.

---

## Coste del proyecto

| Elemento | Precio aproximado |
|---|---|
| ESP32-S3 N16R8 | 8–12 USD |
| Pantalla ST7789 2.0" | 6–10 USD |
| Cables, carcasa, fuente | 5–10 USD |
| **Total** | **~20–30 USD** |

Sin coste recurrente: las cinco fuentes de datos son gratuitas.

---

## Lo que este proyecto NO es

Para evitar expectativas equivocadas:

| No es | Por qué |
|---|---|
| Un panel táctil | la pantalla no tiene táctil |
| Un lector de sensores | no lleva ninguno; los datos vienen de internet |
| Autónomo sin WiFi | necesita red para todo salvo el reloj |
| Precisión financiera | los precios son informativos, no para operar |
| Un producto terminado | es un proyecto funcional y documentado, sin carcasa ni certificaciones |
