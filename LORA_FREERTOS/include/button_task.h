/*
 * =============================================================================
 *  button_task.h  —  WIFI_CONFIG_SW (GPIO7) button monitor task
 *
 *  Short press (< 5 s) → launch_config_portal()
 *  Long press  (≥ 5 s) → erase NVS params + esp_restart()
 * =============================================================================
 */

#ifndef BUTTON_TASK_H
#define BUTTON_TASK_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  FreeRTOS task: polls WIFI_CONFIG_SW every 100 ms.
 *         Stack: 2048 bytes   Priority: 3   Core: 0
 */
void button_task(void *pvParam);

#ifdef __cplusplus
}
#endif
#endif /* BUTTON_TASK_H */
