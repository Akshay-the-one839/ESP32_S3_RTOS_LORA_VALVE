/*
 * =============================================================================
 *  wifi_portal.h  —  SoftAP config portal: launch, stop, AP IP setup
 * =============================================================================
 */

#ifndef WIFI_PORTAL_H
#define WIFI_PORTAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

/** Start SoftAP + webserver. Called from wifi_init_sta when no credentials. */
void portal_start(void);

/** Stop webserver and close portal. */
void portal_stop(void);

/** Returns true if portal is currently active. */
bool portal_is_active(void);

/**
 * @brief  Launch portal on demand (button short press).
 *         Switches to APSTA, starts portal, waits SOFTAP_TIMEOUT_MS,
 *         then returns to STA mode automatically.
 */
void launch_config_portal(void);

#ifdef __cplusplus
}
#endif
#endif /* WIFI_PORTAL_H */
