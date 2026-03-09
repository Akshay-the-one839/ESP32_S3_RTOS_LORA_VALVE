/*
 * =============================================================================
 *  wifi_portal.c  —  SoftAP config portal: AP setup, start, stop, timeout
 * =============================================================================
 */

#include "wifi_portal.h"
#include "http_server.h"
#include "app_config.h"

#include <string.h>
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_log.h"
#include "esp_system.h"
#include "driver/gpio.h"
#include "lwip/ip_addr.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG      = "PORTAL";
static bool        s_active = false;

/* =============================================================================
 *  Internal: set AP IP to 192.168.4.1
 * =============================================================================*/
static void set_ap_ip(esp_netif_t *ap_netif)
{
    esp_netif_ip_info_t ip;
    IP4_ADDR(&ip.ip,      192, 168, 4, 1);
    IP4_ADDR(&ip.gw,      192, 168, 4, 1);
    IP4_ADDR(&ip.netmask, 255, 255, 255, 0);
    esp_netif_dhcps_stop(ap_netif);
    esp_netif_set_ip_info(ap_netif, &ip);
    esp_netif_dhcps_start(ap_netif);
}

/* =============================================================================
 *  Internal: switch to APSTA and start SoftAP
 * =============================================================================*/
static void start_softap(void)
{
    esp_netif_t *ap_netif = esp_netif_create_default_wifi_ap();

    esp_wifi_set_mode(WIFI_MODE_APSTA);

    wifi_config_t ap_cfg = {0};
    strncpy((char *)ap_cfg.ap.ssid,     SOFTAP_SSID,
            sizeof(ap_cfg.ap.ssid)     - 1);
    strncpy((char *)ap_cfg.ap.password, SOFTAP_PASS,
            sizeof(ap_cfg.ap.password) - 1);
    ap_cfg.ap.ssid_len       = (uint8_t)strlen(SOFTAP_SSID);
    ap_cfg.ap.max_connection = 4;
    ap_cfg.ap.authmode       = WIFI_AUTH_WPA_WPA2_PSK;

    esp_wifi_set_config(WIFI_IF_AP, &ap_cfg);
    esp_wifi_start();
    set_ap_ip(ap_netif);

    ESP_LOGI(TAG, "SoftAP started: [%s]  IP=192.168.4.1", SOFTAP_SSID);
}

/* =============================================================================
 *  portal_start  —  called when no WiFi credentials exist
 * =============================================================================*/
void portal_start(void)
{
    if (s_active) return;
    start_softap();
    config_server_start();
    s_active = true;
    ESP_LOGI(TAG, "Portal active at http://192.168.4.1");
}

/* =============================================================================
 *  portal_stop
 * =============================================================================*/
void portal_stop(void)
{
    config_server_stop();
    s_active = false;
    ESP_LOGI(TAG, "Portal stopped.");
}

/* =============================================================================
 *  portal_is_active
 * =============================================================================*/
bool portal_is_active(void)
{
    return s_active;
}

/* =============================================================================
 *  launch_config_portal  —  called on short button press
 * =============================================================================*/
void launch_config_portal(void)
{
    if (s_active) return;

    ESP_LOGI(TAG, "Launching config portal on demand...");

    /* 10 fast LED blinks as visual feedback */
    for (int i = 0; i < 10; i++) {
        gpio_set_level(LED_PIN, 1); vTaskDelay(pdMS_TO_TICKS(500));
        gpio_set_level(LED_PIN, 0); vTaskDelay(pdMS_TO_TICKS(500));
    }

    esp_wifi_stop();
    start_softap();
    config_server_start();
    s_active = true;

    /* Wait SOFTAP_TIMEOUT_MS then auto-close and return to STA */
    uint32_t elapsed = 0;
    while (elapsed < (uint32_t)SOFTAP_TIMEOUT_MS) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        elapsed += 1000;
    }

    portal_stop();
    esp_wifi_stop();
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_start();
    esp_wifi_connect();

    ESP_LOGI(TAG, "Portal timed out — returned to STA mode.");
}
