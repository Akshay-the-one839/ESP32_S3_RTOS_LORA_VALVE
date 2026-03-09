/*
 * =============================================================================
 *  button_task.c  —  WIFI_CONFIG_SW (GPIO7) button monitor
 *
 *  Short press (released before 5 s) → launch_config_portal()
 *  Long press  (held ≥ 5 s)          → erase NVS + esp_restart()
 * =============================================================================
 */

#include "button_task.h"
#include "wifi_portal.h"
#include "nvs_storage.h"
#include "app_config.h"

#include "esp_log.h"
#include "esp_system.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "BTN";

void button_task(void *pvParam)
{
    ESP_LOGI(TAG, "button_task started — monitoring GPIO%d", WIFI_CONFIG_SW);

    bool       long_press_armed = false;
    TickType_t press_start      = 0;

    while (1) {

        if (gpio_get_level(WIFI_CONFIG_SW) == 0) {

            if (!long_press_armed) {
                long_press_armed = true;
                press_start      = xTaskGetTickCount();
                ESP_LOGI(TAG, "Button pressed...");
            } else {
                uint32_t held_ms =
                    (uint32_t)((xTaskGetTickCount() - press_start)
                               * portTICK_PERIOD_MS);

                if (held_ms >= 5000) {
                    /* ---- Long press: erase + restart ---- */
                    ESP_LOGW(TAG, "Long press — erasing params and restarting");

                    gpio_set_level(LED_PIN, 1);
                    vTaskDelay(pdMS_TO_TICKS(2000));
                    gpio_set_level(LED_PIN, 0);
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    gpio_set_level(LED_PIN, 1);
                    vTaskDelay(pdMS_TO_TICKS(2000));
                    gpio_set_level(LED_PIN, 0);
                    vTaskDelay(pdMS_TO_TICKS(500));

                    nvs_erase_parameters();
                    esp_restart();
                }
            }

        } else {

            if (long_press_armed) {
                long_press_armed = false;
                ESP_LOGI(TAG, "Short press — launching config portal");
                launch_config_portal();
            }
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
