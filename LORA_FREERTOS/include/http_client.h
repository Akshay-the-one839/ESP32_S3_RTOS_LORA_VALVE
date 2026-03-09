/*
 * =============================================================================
 *  http_client.h  —  HTTP GET/POST to qbitronics server + poll/update tasks
 * =============================================================================
 */

#ifndef HTTP_CLIENT_H
#define HTTP_CLIENT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app_config.h"

/** Connectivity check via comparevN.php round-robin. Returns HTTP code. */
int  compareid(const char *slaveT);

/** Block until WiFi connected AND server returns 200. */
void wait_for_internet(const char *slaveT);

/** Fetch valve commands for one slave. Returns true on success. */
bool readServer(const char *sl, server_payload_t *out);

/** Build exact LoRa TX string: {LABEL}{v1}*{vs1}*...{v8}*{vs8}*{bwmin}* */
int  build_lora_tx_buf(char *buf, size_t buf_len,
                       char slread, const server_payload_t *sp);

/** HTTP POST valve ACK data back to server. */
void updateServer(const ack_data_t *ack);

/** FreeRTOS task: polls server for all 3 slaves, queues TX jobs.
 *  Stack: 8192  Priority: 2  Core: 0 */
void server_poll_task(void *pvParam);

/** FreeRTOS task: receives ACK from update_queue, calls updateServer().
 *  Stack: 4096  Priority: 2  Core: 0 */
void server_update_task(void *pvParam);

#ifdef __cplusplus
}
#endif
#endif /* HTTP_CLIENT_H */
