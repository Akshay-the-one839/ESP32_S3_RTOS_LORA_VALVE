/*
 * =============================================================================
 *  wifi_manager.h  —  WiFi STA init and reconnect event handler
 *
 *  Button monitoring  → button_task.h
 *  Portal launch      → wifi_portal.h
 *  HTTP server        → http_server.h
 *  HTTP page handlers → http_handlers.h
 * =============================================================================
 */

#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Init WiFi. If saved credentials exist → STA mode.
 *         If no credentials → launch SoftAP config portal.
 *         Registers WiFi and IP event handlers.
 */
void wifi_init_sta(void);

#ifdef __cplusplus
}
#endif
#endif /* WIFI_MANAGER_H */
