/*
 * =============================================================================
 *  http_server.c  —  Config portal HTTP server: start and stop
 *
 *  Registers all URI handlers from http_handlers.c.
 *  Called by wifi_portal.c when SoftAP is launched.
 * =============================================================================
 */

#include "http_server.h"
#include "http_handlers.h"

#include "esp_http_server.h"
#include "esp_log.h"

static const char *TAG    = "HTTP_SRV";
static httpd_handle_t s_server = NULL;

void config_server_start(void)
{
    if (s_server) return;   /* already running */

    httpd_config_t cfg   = HTTPD_DEFAULT_CONFIG();
    cfg.max_uri_handlers = 16;
    cfg.stack_size       = 8192;
    cfg.max_resp_headers = 16;
    cfg.lru_purge_enable = true;

    if (httpd_start(&s_server, &cfg) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start HTTP server");
        return;
    }

    /* ---- Page handlers ---- */
    httpd_uri_t root        = {"/",              HTTP_GET,  handler_root_get,          NULL};
    httpd_uri_t config      = {"/config",        HTTP_GET,  handler_config_get,        NULL};
    httpd_uri_t dev_cfg     = {"/device_config", HTTP_GET,  handler_device_config_get, NULL};
    httpd_uri_t info        = {"/info",          HTTP_GET,  handler_info_get,          NULL};
    httpd_uri_t exit_page   = {"/exit",          HTTP_GET,  handler_exit_get,          NULL};

    /* ---- POST handlers ---- */
    httpd_uri_t save_wifi   = {"/save_wifi",     HTTP_POST, handler_save_wifi_post,    NULL};
    httpd_uri_t save_device = {"/save_device",   HTTP_POST, handler_save_device_post,  NULL};

    /* ---- Captive portal probes ---- */
    httpd_uri_t gen204      = {"/generate_204",        HTTP_GET, handler_captive_redirect, NULL};
    httpd_uri_t gen204b     = {"/generate204",         HTTP_GET, handler_captive_redirect, NULL};
    httpd_uri_t hotspot     = {"/hotspot-detect.html", HTTP_GET, handler_captive_redirect, NULL};
    httpd_uri_t ncsi        = {"/ncsi.txt",            HTTP_GET, handler_captive_redirect, NULL};
    httpd_uri_t success     = {"/success.txt",         HTTP_GET, handler_captive_redirect, NULL};
    httpd_uri_t canonical   = {"/canonical.html",      HTTP_GET, handler_captive_redirect, NULL};

    /* ---- Wildcard — must be registered LAST ---- */
    httpd_uri_t wildcard    = {"/*",             HTTP_GET,  handler_wildcard,           NULL};

    httpd_register_uri_handler(s_server, &root);
    httpd_register_uri_handler(s_server, &config);
    httpd_register_uri_handler(s_server, &dev_cfg);
    httpd_register_uri_handler(s_server, &info);
    httpd_register_uri_handler(s_server, &exit_page);
    httpd_register_uri_handler(s_server, &save_wifi);
    httpd_register_uri_handler(s_server, &save_device);
    httpd_register_uri_handler(s_server, &gen204);
    httpd_register_uri_handler(s_server, &gen204b);
    httpd_register_uri_handler(s_server, &hotspot);
    httpd_register_uri_handler(s_server, &ncsi);
    httpd_register_uri_handler(s_server, &success);
    httpd_register_uri_handler(s_server, &canonical);
    httpd_register_uri_handler(s_server, &wildcard);

    ESP_LOGI(TAG, "Config portal HTTP server started.");
}

void config_server_stop(void)
{
    if (s_server) {
        httpd_stop(s_server);
        s_server = NULL;
        ESP_LOGI(TAG, "HTTP server stopped.");
    }
}
