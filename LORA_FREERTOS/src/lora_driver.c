/*
 * =============================================================================
 *  lora_driver.c  —  LoRa E32 UART driver, AUX ISR, TX task, RX task
 * =============================================================================
 */

#include "lora_driver.h"
#include "app_config.h"

#include <string.h>
#include "esp_log.h"
#include "driver/uart.h"
#include "driver/gpio.h"

static const char *TAG = "LORA";

/* =============================================================================
 *  lora_uart_init
 * =============================================================================*/
void lora_uart_init(void)
{
    uart_config_t ucfg = {
        .baud_rate  = LORA_UART_BAUD,
        .data_bits  = UART_DATA_8_BITS,
        .parity     = UART_PARITY_DISABLE,
        .stop_bits  = UART_STOP_BITS_1,
        .flow_ctrl  = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(LORA_UART_PORT,
                                        LORA_UART_BUF_SIZE,
                                        LORA_UART_BUF_SIZE,
                                        0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(LORA_UART_PORT, &ucfg));
    ESP_ERROR_CHECK(uart_set_pin(LORA_UART_PORT,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    ESP_LOGI(TAG, "UART0 init: 9600 8N1 (GPIO43=TX, GPIO44=RX)");
}

/* =============================================================================
 *  aux_isr_handler  — IRAM-safe, FALLING edge on AUX_PIN
 * =============================================================================*/
void IRAM_ATTR aux_isr_handler(void *arg)
{
    uint8_t dummy = 1;
    BaseType_t woken = pdFALSE;
    xQueueSendFromISR(aux_event_queue, &dummy, &woken);
    portYIELD_FROM_ISR(woken);
}

/* =============================================================================
 *  parse_lora_rx
 *  Exact same fixed-offset substring logic as Arduino get_serial().
 *  Offsets: vu1=rec[3] state1=rec[5], vu2=rec[7] state2=rec[9] ... etc.
 * =============================================================================*/
bool parse_lora_rx(const char *rec, ack_data_t *out)
{
    if (!rec || rec[0] != '$') return false;

    out->SID = rec[1];
    if (out->SID != 'A' && out->SID != 'B' && out->SID != 'C') {
        ESP_LOGI(TAG, "SID='%c' — keepalive, ignoring.", out->SID);
        return false;
    }

    ESP_LOGI(TAG, "START-%c parsing ACK...", out->SID);
    gpio_set_level(SIG_PIN, 1);

    static const int offsets[8][2] = {
        { 3, 5}, { 7, 9}, {11,13}, {15,17},
        {19,21}, {23,25}, {27,29}, {31,33}
    };

    size_t reclen = strlen(rec);

    for (int i = 0; i < 8; i++) {
        char vu    = (reclen > (size_t)offsets[i][0]) ? rec[offsets[i][0]] : '0';
        char state = (reclen > (size_t)offsets[i][1]) ? rec[offsets[i][1]] : '0';
        char expected = (char)('1' + i);

        ESP_LOGI(TAG, "  V%d: vu='%c' state='%c'", i+1, vu, state);

        out->vack[i][0] = (vu == expected && state == '1') ? '1' : '0';
        out->vack[i][1] = '\0';
    }

    gpio_set_level(SIG_PIN, 0);
    return true;
}

/* =============================================================================
 *  lora_tx_task  — Priority 2, Core 1
 * =============================================================================*/
void lora_tx_task(void *pvParam)
{
    ESP_LOGI(TAG, "lora_tx_task started");
    tx_job_t job;

    while (1) {
        if (xQueueReceive(poll_queue, &job, portMAX_DELAY) != pdTRUE) continue;

        if (xSemaphoreTake(lora_mutex, pdMS_TO_TICKS(5000)) != pdTRUE) {
            ESP_LOGE(TAG, "lora_mutex timeout in tx_task");
            continue;
        }

        if (job.changed) {
            gpio_set_level(SIG_PIN, 1);
            for (int k = 0; k < 5; k++) {
                uart_write_bytes(LORA_UART_PORT,
                                 job.tx_buf, strlen(job.tx_buf));
                ESP_LOGI(TAG, "TX[%d]: %s", k+1, job.tx_buf);
                vTaskDelay(pdMS_TO_TICKS(100));
            }
            gpio_set_level(SIG_PIN, 0);
        } else {
            for (int k = 0; k < 5; k++) {
                uart_write_bytes(LORA_UART_PORT,
                                 job.tx_buf, strlen(job.tx_buf));
                vTaskDelay(pdMS_TO_TICKS(100));
            }
            ESP_LOGD(TAG, "Keepalive: '%s'", job.tx_buf);
        }

        xSemaphoreGive(lora_mutex);

        /* Open 2500ms RX window after TX burst */
        gpio_isr_handler_add(AUX_PIN, aux_isr_handler, NULL);
        vTaskDelay(pdMS_TO_TICKS(2500));
        gpio_isr_handler_remove(AUX_PIN);
    }
}

/* =============================================================================
 *  lora_rx_task  — Priority 4 (highest), Core 1
 * =============================================================================*/
void lora_rx_task(void *pvParam)
{
    ESP_LOGI(TAG, "lora_rx_task started (Priority 4)");
    uint8_t dummy;

    while (1) {
        if (xQueueReceive(aux_event_queue, &dummy, portMAX_DELAY) != pdTRUE)
            continue;

        ESP_LOGI(TAG, "AUX TRIGGERED");

        if (xSemaphoreTake(lora_mutex, pdMS_TO_TICKS(3000)) != pdTRUE) {
            ESP_LOGE(TAG, "lora_mutex timeout in rx_task");
            continue;
        }

        char rxbuf[256] = {0};
        int  idx = 0;
        bool got_start = false;

        /* Wait for '$' start byte (up to 2 s) */
        TickType_t t0 = xTaskGetTickCount();
        while (xTaskGetTickCount() - t0 < pdMS_TO_TICKS(2000)) {
            uint8_t c;
            if (uart_read_bytes(LORA_UART_PORT, &c, 1,
                                pdMS_TO_TICKS(100)) > 0 && c == '$') {
                rxbuf[idx++] = (char)c;
                got_start = true;
                break;
            }
        }

        if (got_start) {
            /* Read remaining bytes until '\n' or timeout (1 s) */
            TickType_t t1 = xTaskGetTickCount();
            while (xTaskGetTickCount() - t1 < pdMS_TO_TICKS(1000)
                   && idx < (int)sizeof(rxbuf) - 1)
            {
                uint8_t c;
                if (uart_read_bytes(LORA_UART_PORT, &c, 1,
                                    pdMS_TO_TICKS(50)) > 0) {
                    if (c == '\n') break;
                    rxbuf[idx++] = (char)c;
                }
            }
            rxbuf[idx] = '\0';

            ESP_LOGI(TAG, "RX: [%s]", rxbuf);

            ack_data_t ack = {0};
            if (parse_lora_rx(rxbuf, &ack)) {
                if (xQueueSend(update_queue, &ack,
                               pdMS_TO_TICKS(500)) != pdTRUE)
                    ESP_LOGW(TAG, "update_queue full — ACK dropped");
            }
        }

        xSemaphoreGive(lora_mutex);
    }
}
