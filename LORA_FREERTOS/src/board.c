/*
 * =============================================================================
 *  board.c  —  GPIO configuration and SPIFFS mount
 * =============================================================================
 */

#include "board.h"
#include "app_config.h"

#include "esp_log.h"
#include "esp_spiffs.h"
#include "driver/gpio.h"

static const char *TAG = "BOARD";

void board_gpio_init(void)
{
    /* Output pins: LED and SIG */
    gpio_config_t out_cfg = {
        .pin_bit_mask = (1ULL << LED_PIN) | (1ULL << SIG_PIN),
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    gpio_config(&out_cfg);
    gpio_set_level(LED_PIN, 0);
    gpio_set_level(SIG_PIN, 0);

    /* Input pins: WIFI_CONFIG_SW, VOLT_PIN, AUX_PIN
     * AUX_PIN interrupt is registered dynamically by lora_tx_task */
    gpio_config_t in_cfg = {
        .pin_bit_mask = (1ULL << WIFI_CONFIG_SW) |
                        (1ULL << VOLT_PIN)        |
                        (1ULL << AUX_PIN),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    gpio_config(&in_cfg);

    /* Install GPIO ISR service — required before gpio_isr_handler_add() */
    gpio_install_isr_service(0);

    ESP_LOGI(TAG, "GPIO initialised.");
}

void board_spiffs_init(void)
{
    esp_vfs_spiffs_conf_t conf = {
        .base_path              = "/spiffs",
        .partition_label        = NULL,
        .max_files              = 5,
        .format_if_mount_failed = true,
    };
    esp_err_t ret = esp_vfs_spiffs_register(&conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPIFFS mount failed: %s", esp_err_to_name(ret));
    } else {
        ESP_LOGI(TAG, "SPIFFS mounted at /spiffs");
    }
}
