/*
 * =============================================================================
 *  wifi_manager.c  —  WiFi STA init and reconnect event handler
 *
 *  Responsibilities:
 *    1. Register WiFi/IP event handlers
 *    2. Start WiFi in STA mode (if credentials saved)
 *       OR hand off to portal_start() (if no credentials)
 *    3. Auto-reconnect on disconnect
 *
 *  Button monitoring  → button_task.c
 *  Portal launch      → wifi_portal.c
 *  HTTP server        → http_server.c
 *  HTTP handlers      → http_handlers.c
 * =============================================================================
 */

#include "wifi_manager.h"
#include "wifi_portal.h"
#include "app_config.h"

#include <string.h>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_log.h"

static const char *TAG = "WIFI_MGR";

/* =============================================================================
 *  WiFi event handler
 * =============================================================================*/
static void wifi_event_handler(void *arg, esp_event_base_t base,
                               int32_t id, void *data)
{
    if (base == WIFI_EVENT) {
        switch (id) {

        case WIFI_EVENT_STA_START:
            ESP_LOGI(TAG, "STA started — connecting...");
            esp_wifi_connect();
            break;

        case WIFI_EVENT_STA_DISCONNECTED:
            ESP_LOGW(TAG, "STA disconnected — retrying...");
            xEventGroupClearBits(wifi_event_group,
                                 WIFI_CONNECTED_BIT | INTERNET_OK_BIT);
            esp_wifi_connect();
            break;

        default:
            break;
        }

    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *ev = (ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&ev->ip_info.ip));
        xEventGroupSetBits(wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

/* =============================================================================
 *  wifi_init_sta
 * =============================================================================*/
void wifi_init_sta(void)
{
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&init_cfg);

    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                               wifi_event_handler, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                               wifi_event_handler, NULL);

    /* Check for saved STA credentials */
    wifi_config_t saved = {0};
    esp_wifi_get_config(WIFI_IF_STA, &saved);

    if (strlen((char *)saved.sta.ssid) > 0) {
        ESP_LOGI(TAG, "Saved SSID: [%s] — connecting in STA mode",
                 saved.sta.ssid);
        esp_wifi_set_mode(WIFI_MODE_STA);
        esp_wifi_start();
    } else {
        /* No credentials — launch SoftAP config portal */
        ESP_LOGI(TAG, "No saved credentials — launching portal");
        portal_start();
    }
}
