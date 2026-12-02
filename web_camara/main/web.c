#include "web.h"

#include <stdio.h>
#include <string.h>

#include "app_config.h"
#include "camera.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "wifi.h"

static const char *TAG = "WEB";
static httpd_handle_t s_server = NULL;

/* ---------------------------------------------------------------- HTML */

static const char kPage[] =
    "<!doctype html><html lang=\"es\"><head><meta charset=\"utf-8\">"
    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
    "<title>ESP32-CAM</title><style>"
    ":root{--bg:#0f172a;--card:#1e293b;--line:#334155;--txt:#e2e8f0;--dim:#94a3b8;--ok:#4ade80}"
    "*{box-sizing:border-box}body{margin:0;padding:16px;background:var(--bg);color:var(--txt);"
    "font-family:system-ui,sans-serif}h1{margin:0 0 4px;font-size:20px}"
    ".sub{color:var(--dim);font-size:13px;margin-bottom:14px}"
    ".view{background:#000;border:1px solid var(--line);border-radius:12px;overflow:hidden;"
    "display:flex;justify-content:center}img{width:100%;max-width:800px;display:block}"
    ".grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:10px;margin-top:14px}"
    ".card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:10px}"
    ".k{color:var(--dim);font-size:11px;text-transform:uppercase;letter-spacing:.06em}"
    ".v{font-size:17px;font-weight:600;margin-top:4px}"
    "</style></head><body>"
    "<h1>ESP32-CAM</h1><div class=\"sub\" id=\"sub\">conectando...</div>"
    "<div class=\"view\"><img src=\"/stream\" alt=\"camara\"></div>"
    "<div class=\"grid\">"
    "<div class=\"card\"><div class=\"k\">Sensor</div><div class=\"v\" id=\"sensor\">-</div></div>"
    "<div class=\"card\"><div class=\"k\">IP</div><div class=\"v\" id=\"ip\">-</div></div>"
    "<div class=\"card\"><div class=\"k\">RSSI</div><div class=\"v\" id=\"rssi\">-</div></div>"
    "<div class=\"card\"><div class=\"k\">Heap libre</div><div class=\"v\" id=\"heap\">-</div></div>"
    "<div class=\"card\"><div class=\"k\">PSRAM libre</div><div class=\"v\" id=\"psram\">-</div></div>"
    "<div class=\"card\"><div class=\"k\">Uptime</div><div class=\"v\" id=\"up\">-</div></div>"
    "</div><script>"
    "const $=id=>document.getElementById(id);"
    "async function tick(){try{const d=await (await fetch('/status')).json();"
    "$('sensor').textContent=d.sensor;$('ip').textContent=d.ip;"
    "$('rssi').textContent=d.rssi+' dBm';$('heap').textContent=(d.heap/1024).toFixed(0)+' KB';"
    "$('psram').textContent=(d.psram/1024).toFixed(0)+' KB';$('up').textContent=d.uptime+' s';"
    "$('sub').textContent='en linea';}catch(e){$('sub').textContent='sin conexion'}}"
    "tick();setInterval(tick,2000);"
    "</script></body></html>";

/* ---------------------------------------------------------------- handlers */

static esp_err_t root_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, kPage, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t capture_handler(httpd_req_t *req)
{
    camera_fb_t *fb = camera_capture();
    if (fb == NULL) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }
    httpd_resp_set_type(req, "image/jpeg");
    httpd_resp_set_hdr(req, "Content-Disposition", "inline; filename=capture.jpg");
    httpd_resp_set_hdr(req, "Connection", "close");
    esp_err_t err = httpd_resp_send(req, (const char *)fb->buf, fb->len);
    camera_return(fb);
    return err;
}

static esp_err_t stream_handler(httpd_req_t *req)
{
    static const char *kBoundary = "frame";
    char part[96];

    httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=frame");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");

    while (true) {
        camera_fb_t *fb = camera_capture();
        if (fb == NULL) {
            break;
        }
        int hlen = snprintf(part, sizeof(part),
                            "--%s\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
                            kBoundary, (unsigned)fb->len);
        if (httpd_resp_send_chunk(req, part, hlen) != ESP_OK ||
            httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len) != ESP_OK ||
            httpd_resp_send_chunk(req, "\r\n", 2) != ESP_OK) {
            camera_return(fb);
            break;
        }
        camera_return(fb);
        vTaskDelay(pdMS_TO_TICKS(50));
    }

    httpd_resp_send_chunk(req, NULL, 0);
    return ESP_OK;
}

static esp_err_t status_handler(httpd_req_t *req)
{
    char body[320];

    int rssi = 0;
    if (!wifi_is_ap()) {
        wifi_ap_record_t ap = {0};
        if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
            rssi = ap.rssi;
        }
    }

    snprintf(body, sizeof(body),
             "{\"sensor\":\"%s\",\"ip\":\"%s\",\"ap\":%s,\"rssi\":%d,"
             "\"heap\":%u,\"psram\":%u,\"uptime\":%lu}",
             camera_sensor_name(), wifi_ip(), wifi_is_ap() ? "true" : "false", rssi,
             (unsigned)esp_get_free_heap_size(),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned long)(esp_timer_get_time() / 1000000));

    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
}

/* ---------------------------------------------------------------- arranque */

esp_err_t web_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = APP_HTTP_PORT;
    config.max_uri_handlers = 8;
    config.stack_size = 8192;
    config.lru_purge_enable = true;

    esp_err_t err = httpd_start(&s_server, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "httpd_start fallo: 0x%x", err);
        return err;
    }

    const httpd_uri_t uri_root     = {.uri = "/",        .method = HTTP_GET, .handler = root_handler};
    const httpd_uri_t uri_capture  = {.uri = "/capture", .method = HTTP_GET, .handler = capture_handler};
    const httpd_uri_t uri_stream   = {.uri = "/stream",  .method = HTTP_GET, .handler = stream_handler};
    const httpd_uri_t uri_status   = {.uri = "/status",  .method = HTTP_GET, .handler = status_handler};

    httpd_register_uri_handler(s_server, &uri_root);
    httpd_register_uri_handler(s_server, &uri_capture);
    httpd_register_uri_handler(s_server, &uri_stream);
    httpd_register_uri_handler(s_server, &uri_status);

    ESP_LOGI(TAG, "servidor HTTP en el puerto %d", APP_HTTP_PORT);
    return ESP_OK;
}
