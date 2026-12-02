#include "wifi.h"

#include <stdio.h>
#include <string.h>

#include "app_config.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

static const char *TAG = "WIFI";

#define GOT_IP_BIT BIT0
#define STA_TIMEOUT_MS 15000

static EventGroupHandle_t s_events;
static char s_ip[16] = "0.0.0.0";
static bool s_ap_mode = false;

static void copy_ip_from(esp_netif_t *netif)
{
    esp_netif_ip_info_t info;
    if (netif != NULL && esp_netif_get_ip_info(netif, &info) == ESP_OK) {
        snprintf(s_ip, sizeof(s_ip), IPSTR, IP2STR(&info.ip));
    }
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "sin conexion, reintentando");
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)data;
        snprintf(s_ip, sizeof(s_ip), IPSTR, IP2STR(&event->ip_info.ip));
        ESP_LOGI(TAG, "conectado, IP %s", s_ip);
        if (s_events != NULL) {
            xEventGroupSetBits(s_events, GOT_IP_BIT);
        }
    }
}

static esp_err_t start_ap(void)
{
    ESP_LOGW(TAG, "modo AP: red \"%s\"", APP_AP_SSID);

    esp_netif_t *netif = esp_netif_create_default_wifi_ap();

    wifi_config_t cfg = {0};
    strncpy((char *)cfg.ap.ssid, APP_AP_SSID, sizeof(cfg.ap.ssid) - 1);
    strncpy((char *)cfg.ap.password, APP_AP_PASSWORD, sizeof(cfg.ap.password) - 1);
    cfg.ap.ssid_len = strlen(APP_AP_SSID);
    cfg.ap.channel = 6;
    cfg.ap.max_connection = 4;
    cfg.ap.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &cfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    s_ap_mode = true;
    copy_ip_from(netif);
    if (strcmp(s_ip, "0.0.0.0") == 0) {
        snprintf(s_ip, sizeof(s_ip), "192.168.4.1");
    }
    ESP_LOGI(TAG, "AP listo: http://%s", s_ip);
    return ESP_OK;
}

esp_err_t wifi_start(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init_cfg));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));

    if (strlen(APP_WIFI_SSID) == 0) {
        ESP_LOGW(TAG, "sin credenciales en app_config.h");
        return start_ap();
    }

    esp_netif_t *netif = esp_netif_create_default_wifi_sta();
    s_events = xEventGroupCreate();

    wifi_config_t cfg = {0};
    strncpy((char *)cfg.sta.ssid, APP_WIFI_SSID, sizeof(cfg.sta.ssid) - 1);
    strncpy((char *)cfg.sta.password, APP_WIFI_PASSWORD, sizeof(cfg.sta.password) - 1);

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &cfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "conectando a \"%s\"...", APP_WIFI_SSID);
    EventBits_t bits = xEventGroupWaitBits(s_events, GOT_IP_BIT, pdFALSE, pdTRUE,
                                           pdMS_TO_TICKS(STA_TIMEOUT_MS));

    if (bits & GOT_IP_BIT) {
        copy_ip_from(netif);
        return ESP_OK;
    }

    ESP_LOGW(TAG, "no se pudo conectar en %d s", STA_TIMEOUT_MS / 1000);
    esp_wifi_stop();
    esp_netif_destroy(netif);
    return start_ap();
}

bool wifi_is_connected(void)
{
    return !s_ap_mode && strcmp(s_ip, "0.0.0.0") != 0;
}

bool wifi_is_ap(void)
{
    return s_ap_mode;
}

const char *wifi_ip(void)
{
    return s_ip;
}
