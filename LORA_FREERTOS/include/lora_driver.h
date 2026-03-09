/*
 * =============================================================================
 *  lora_driver.h  —  LoRa E32 UART driver, AUX ISR, TX task, RX task
 * =============================================================================
 */

#ifndef LORA_DRIVER_H
#define LORA_DRIVER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app_config.h"

/** Init UART0 for LoRa E32: 9600 8N1, GPIO43=TX GPIO44=RX */
void lora_uart_init(void);

/** AUX pin FALLING-edge ISR. Posts to aux_event_queue. IRAM-safe. */
void IRAM_ATTR aux_isr_handler(void *arg);

/** Parse '$A...' / '$B...' / '$C...' ACK string into ack_data_t.
 *  Uses same fixed-offset logic as original Arduino get_serial(). */
bool parse_lora_rx(const char *rec, ack_data_t *out);

/** FreeRTOS task: receives tx_job_t, sends to LoRa via UART (5 retries).
 *  Stack: 4096  Priority: 2  Core: 1 */
void lora_tx_task(void *pvParam);

/** FreeRTOS task: wakes on AUX ISR, reads UART, parses ACK, posts to update_queue.
 *  Stack: 4096  Priority: 4  Core: 1 */
void lora_rx_task(void *pvParam);

#ifdef __cplusplus
}
#endif
#endif /* LORA_DRIVER_H */
