/*
 * 10 - Cámara web IP
 * ==================
 * El ESP32-S3 sirve la imagen de la OV2640 por HTTP:
 *
 *   /          página con el stream en vivo
 *   /stream    MJPEG (multipart/x-mixed-replace)
 *   /capture   una foto JPEG
 *   /status    JSON con estado del equipo
 *
 * Se conecta a la red de casa (STA) si hay credenciales en app_config.h;
 * si no, crea su propia red (AP) en 192.168.4.1.
 */

#include "esp_log.h"
#include "nvs_flash.h"

#include "camera.h"
#include "web.h"
#include "wifi.h"

static const char *TAG = "MAIN";

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "=== ESP32-CAM ===");

    ESP_ERROR_CHECK(camera_init());
    ESP_ERROR_CHECK(wifi_start());
    ESP_ERROR_CHECK(web_start());

    ESP_LOGI(TAG, "listo -> http://%s", wifi_ip());
    if (wifi_is_ap()) {
        ESP_LOGI(TAG, "conectate a la red del ESP32 y abre esa URL");
    }
}
