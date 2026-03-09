/*
 * =============================================================================
 *  main.c  —  Application entry point (ESP32-S3 Zero Mini, ESP-IDF + FreeRTOS)
 *
 *  Only does:
 *    1. Define all global variables (NVS strings, RTOS handles, state cache)
 *    2. Init peripherals (NVS, SPIFFS, GPIO, UART)
 *    3. Create FreeRTOS sync objects
 *    4. Start WiFi
 *    5. Start auto-reset timer
 *    6. Check config button at boot
 *    7. Spawn all tasks
 *
 *  Task map:
 *    Core 0: wifi_manager (removed — logic split into wifi_manager.c)
 *            button_task      prio 3
 *            server_poll_task prio 2
 *            server_update    prio 2
 *    Core 1: lora_rx_task     prio 4  ← highest
 *            lora_tx_task     prio 2
 * =============================================================================
 */

#include <stdio.h>
#include "app_config.h"
#include "board.h"
#include "nvs_storage.h"
#include "wifi_manager.h"
#include "wifi_portal.h"
#include "button_task.h"
#include "http_client.h"
#include "lora_driver.h"

#include "nvs_flash.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/timers.h"

static const char *TAG = "MAIN";

/* =============================================================================
 *  GLOBAL DEFINITIONS  (declared extern in app_config.h)
 * =============================================================================*/
char g_deviceid[20]  = {0};
char g_tokenid[20]   = {0};
char g_slaveid1[20]  = {0};
char g_slaveid2[20]  = {0};
char g_slaveid3[20]  = {0};

SemaphoreHandle_t  lora_mutex       = NULL;
QueueHandle_t      aux_event_queue  = NULL;
QueueHandle_t      update_queue     = NULL;
QueueHandle_t      poll_queue       = NULL;
EventGroupHandle_t wifi_event_group = NULL;

slave_prev_t g_prev[3] = {0};
int          g_val      = 0;

static volatile uint32_t s_seconds = 0;

/* =============================================================================
 *  Auto-reset timer callback — fires every 1 second
 * =============================================================================*/
static void auto_reset_timer_cb(TimerHandle_t xTimer)
{
    s_seconds++;
    uint32_t hh = s_seconds / 3600;
    uint32_t mm = (s_seconds % 3600) / 60;
    uint32_t ss =  s_seconds % 60;
    ESP_LOGI("TIMER", "Uptime: %02lu:%02lu:%02lu", hh, mm, ss);

    if (s_seconds >= RESET_TIME_SECONDS) {
        ESP_LOGW("TIMER", "6 hours elapsed — restarting.");
        vTaskDelay(pdMS_TO_TICKS(300));
        esp_restart();
    }
}

/* =============================================================================
 *  app_main
 * =============================================================================*/
void app_main(void)
{
    /* 1. Reset reason */
    esp_reset_reason_t r = esp_reset_reason();
    const char *rs = "Unknown";
    switch(r) {
        case ESP_RST_POWERON:   rs = "Power-on";        break;
        case ESP_RST_SW:        rs = "Software reset";  break;
        case ESP_RST_PANIC:     rs = "Panic";           break;
        case ESP_RST_INT_WDT:   rs = "Interrupt WDT";  break;
        case ESP_RST_TASK_WDT:  rs = "Task WDT";       break;
        case ESP_RST_BROWNOUT:  rs = "Brownout";       break;
        case ESP_RST_DEEPSLEEP: rs = "Deep sleep";      break;
        default: break;
    }
    ESP_LOGI(TAG, "===== LoRa Gateway Boot =====");
    ESP_LOGI(TAG, "Reset reason: %s", rs);

    /* 2. NVS */
    esp_err_t nvs_err = nvs_flash_init();
    if (nvs_err == ESP_ERR_NVS_NO_FREE_PAGES ||
        nvs_err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        nvs_err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(nvs_err);
    nvs_load_parameters();

    /* 3. SPIFFS */
    board_spiffs_init();

    /* 4. GPIO */
    board_gpio_init();

    /* 5. UART */
    lora_uart_init();

    /* 6. FreeRTOS sync objects */
    lora_mutex       = xSemaphoreCreateMutex();
    aux_event_queue  = xQueueCreate(10, sizeof(uint8_t));
    update_queue     = xQueueCreate(10, sizeof(ack_data_t));
    poll_queue       = xQueueCreate(20, sizeof(tx_job_t));
    wifi_event_group = xEventGroupCreate();

    configASSERT(lora_mutex);
    configASSERT(aux_event_queue);
    configASSERT(update_queue);
    configASSERT(poll_queue);
    configASSERT(wifi_event_group);
    ESP_LOGI(TAG, "RTOS objects created.");

    /* 7. WiFi */
    wifi_init_sta();

    /* 8. Auto-reset timer (replaces Arduino Ticker) */
    TimerHandle_t tmr = xTimerCreate("auto_rst",
                                     pdMS_TO_TICKS(1000),
                                     pdTRUE, NULL,
                                     auto_reset_timer_cb);
    configASSERT(tmr);
    xTimerStart(tmr, 0);
    ESP_LOGI(TAG, "Auto-reset timer started.");

    /* 9. Boot-time button check */
    vTaskDelay(pdMS_TO_TICKS(50));
    if (gpio_get_level(WIFI_CONFIG_SW) == 0) {
        vTaskDelay(pdMS_TO_TICKS(50));
        if (gpio_get_level(WIFI_CONFIG_SW) == 0) {
            ESP_LOGI(TAG, "Config button held at boot — launching portal");
            launch_config_portal();
        }
    }

    /* 10. Spawn tasks */
    ESP_LOGI(TAG, "Spawning tasks...");

    xTaskCreatePinnedToCore(button_task,        "btn",        2048, NULL, 3, NULL, 0);
    xTaskCreatePinnedToCore(server_poll_task,   "srv_poll",   8192, NULL, 2, NULL, 0);
    xTaskCreatePinnedToCore(server_update_task, "srv_upd",    4096, NULL, 2, NULL, 0);
    xTaskCreatePinnedToCore(lora_tx_task,       "lora_tx",    4096, NULL, 2, NULL, 1);
    xTaskCreatePinnedToCore(lora_rx_task,       "lora_rx",    4096, NULL, 4, NULL, 1);

    ESP_LOGI(TAG, "All tasks started.");
}
