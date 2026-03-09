/*
 * =============================================================================
 *  http_handlers.h  —  All HTTP GET/POST handler function declarations
 * =============================================================================
 */

#ifndef HTTP_HANDLERS_H
#define HTTP_HANDLERS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "esp_http_server.h"

/* Page handlers */
esp_err_t handler_root_get          (httpd_req_t *req); /* GET /              */
esp_err_t handler_config_get        (httpd_req_t *req); /* GET /config        */
esp_err_t handler_device_config_get (httpd_req_t *req); /* GET /device_config */
esp_err_t handler_info_get          (httpd_req_t *req); /* GET /info          */
esp_err_t handler_exit_get          (httpd_req_t *req); /* GET /exit          */

/* POST handlers */
esp_err_t handler_save_wifi_post    (httpd_req_t *req); /* POST /save_wifi    */
esp_err_t handler_save_device_post  (httpd_req_t *req); /* POST /save_device  */

/* Captive portal */
esp_err_t handler_captive_redirect  (httpd_req_t *req); /* GET /generate_204 etc */
esp_err_t handler_wildcard          (httpd_req_t *req); /* GET / (wildcard) */

#ifdef __cplusplus
}
#endif
#endif /* HTTP_HANDLERS_H */
