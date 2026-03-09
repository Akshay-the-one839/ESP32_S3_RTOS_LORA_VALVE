/*
 * =============================================================================
 *  http_handlers.c  —  All HTTP request handlers and HTML page definitions
 *
 *  Contains:
 *    - Common CSS string
 *    - All 4 HTML page strings
 *    - URL decode helper
 *    - All GET handlers
 *    - All POST handlers
 *    - Captive portal redirect + wildcard handler
 * =============================================================================
 */

#include "http_handlers.h"
#include "app_config.h"
#include "nvs_storage.h"

#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "HTTP_HDL";

/* =============================================================================
 *  COMMON CSS
 * =============================================================================*/
static const char *common_css =
    "<style>"
    "body{font-family:Arial,sans-serif;margin:0;padding:20px;background:#f5f5f5;}"
    "h2,h3{color:#333;margin-bottom:20px;}"
    "input[type='text']{"
        "width:100%;padding:12px;margin:8px 0;"
        "border:1px solid #ddd;border-radius:4px;"
        "box-sizing:border-box;font-size:16px;}"
    "button,input[type='submit']{"
        "width:100%;padding:15px;margin:10px 0;"
        "background:#2196F3;color:white;border:none;"
        "border-radius:4px;font-size:16px;cursor:pointer;}"
    "button:hover,input[type='submit']:hover{background:#1976D2;}"
    ".container{"
        "max-width:600px;margin:0 auto;background:white;"
        "padding:20px;border-radius:8px;box-sizing:border-box;}"
    ".label{font-weight:bold;margin-top:10px;display:block;color:#555;}"
    ".network-list{list-style:none;padding:0;margin:20px 0;}"
    ".network-item{"
        "padding:15px;margin:5px 0;background:white;"
        "border:1px solid #ddd;border-radius:4px;cursor:pointer;"
        "display:flex;justify-content:space-between;align-items:center;}"
    ".network-item:hover{background:#f0f0f0;}"
    ".network-name{font-weight:bold;color:#333;}"
    ".signal{color:#666;font-size:12px;}"
    ".info-box{"
        "background:#e3f2fd;padding:15px;"
        "border-left:4px solid #2196F3;margin:20px 0;border-radius:4px;}"
    ".info-title{color:#d32f2f;font-weight:bold;font-size:18px;margin-bottom:10px;}"
    ".info-text{color:#555;line-height:1.6;margin:5px 0;}"
    "a{text-decoration:none;}"
    "</style>";

/* =============================================================================
 *  HTML PAGES
 * =============================================================================*/
static const char *main_menu_html =
    "<!DOCTYPE html><html><head>"
    "<meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>SMART LORAWAN</title>%s</head><body>"
    "<div class='container'>"
    "<h2>WiFiManager</h2><h3>SMART LORAWAN</h3>"
    "<a href='/device_config'><button>Device Config</button></a>"
    "<a href='/config'><button>Configure WiFi</button></a>"
    "<a href='/info'><button>Info</button></a>"
    "<a href='/exit'><button>Exit</button></a>"
    "</div></body></html>";

static const char *wifi_scan_html_start =
    "<!DOCTYPE html><html><head>"
    "<meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Configure WiFi</title>%s"
    "<script>"
    "function selectNetwork(ssid){"
    "document.getElementById('ssid').value=ssid;"
    "document.getElementById('password').focus();}"
    "</script>"
    "</head><body><div class='container'>"
    "<h2>Available Networks</h2>"
    "<ul class='network-list'>";

static const char *wifi_scan_html_end =
    "</ul>"
    "<form action='/save_wifi' method='post'>"
    "<span class='label'>SSID</span>"
    "<input type='text' id='ssid' name='ssid' required>"
    "<span class='label'>Password</span>"
    "<input type='text' id='password' name='password'>"
    "<label style='display:block;margin:15px 0;'>"
    "<input type='checkbox' "
    "onclick='var p=document.getElementById(\"password\");"
    "p.type=this.checked?\"text\":\"password\"'>"
    " Show Password</label>"
    "<input type='submit' value='Connect'>"
    "<a href='/'><button type='button'>Back</button></a>"
    "</form></div></body></html>";

static const char *device_config_html =
    "<!DOCTYPE html><html><head>"
    "<meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Device Config</title>%s"
    "</head><body><div class='container'>"
    "<h2>SMART LORAWAN CONFIG</h2>"
    "<form action='/save_device' method='post'>"
    "<span class='label'>Device ID</span>"
    "<input type='text' name='device_id' maxlength='19'>"
    "<span class='label'>Token ID</span>"
    "<input type='text' name='token_id' maxlength='19'>"
    "<span class='label'>Slave ID 1</span>"
    "<input type='text' name='slave_id1' maxlength='19'>"
    "<span class='label'>Slave ID 2</span>"
    "<input type='text' name='slave_id2' maxlength='19'>"
    "<span class='label'>Slave ID 3</span>"
    "<input type='text' name='slave_id3' maxlength='19'>"
    "<input type='submit' value='Save'>"
    "<a href='/'><button type='button'>Back</button></a>"
    "</form>"
    "<div class='info-box'>"
    "<div class='info-title'>New Qbitronics</div>"
    "<div class='info-text'>"
    "#1156-A, Behind Sungam<br>Sindamani Bus Stop,<br>"
    "Trichy Main Road,<br>Ramanathapuram (Po),<br>Coimbatore - 641045"
    "</div>"
    "<div class='info-text'><b>Office:</b> +0422-3593306, +91-9629659111</div>"
    "<div class='info-text'><b>E-mail:</b> inquire@qbitronics.com</div>"
    "<div class='info-text'><b>Web:</b> www.qbitronics.com</div>"
    "</div></div></body></html>";

static const char *info_html =
    "<!DOCTYPE html><html><head>"
    "<meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Info</title>%s"
    "</head><body><div class='container'>"
    "<h2>Device Information</h2>"
    "<div class='info-box'>"
    "<div class='info-text'><b>Device:</b> SMART LORAWAN Gateway</div>"
    "<div class='info-text'><b>AP SSID:</b> SMART LORAWAN</div>"
    "<div class='info-text'><b>IP Address:</b> 192.168.4.1</div>"
    "</div>"
    "<div class='info-box'>"
    "<div class='info-title'>New Qbitronics</div>"
    "<div class='info-text'>"
    "#1156-A, Behind Sungam<br>Sindamani Bus Stop,<br>"
    "Trichy Main Road,<br>Ramanathapuram (Po),<br>Coimbatore - 641045"
    "</div>"
    "<div class='info-text'><b>Office:</b> +0422-3593306, +91-9629659111</div>"
    "<div class='info-text'><b>E-mail:</b> inquire@qbitronics.com</div>"
    "<div class='info-text'><b>Web:</b> www.qbitronics.com</div>"
    "</div>"
    "<a href='/'><button>Back</button></a>"
    "</div></body></html>";

/* =============================================================================
 *  URL decode helper
 * =============================================================================*/
static void url_decode(char *dst, const char *src)
{
    char a, b;
    while (*src) {
        if ((*src == '%') &&
            ((a = src[1]) && (b = src[2])) &&
            isxdigit((unsigned char)a) &&
            isxdigit((unsigned char)b))
        {
            a = (char)((a >= 'A') ? (a & 0xdf) - 'A' + 10 : a - '0');
            b = (char)((b >= 'A') ? (b & 0xdf) - 'A' + 10 : b - '0');
            *dst++ = (char)(16 * a + b);
            src += 3;
        } else if (*src == '+') {
            *dst++ = ' '; src++;
        } else {
            *dst++ = *src++;
        }
    }
    *dst = '\0';
}

/* =============================================================================
 *  GET /  — Main menu
 * =============================================================================*/
esp_err_t handler_root_get(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    char *resp = malloc(6144);
    if (!resp) { httpd_resp_send_500(req); return ESP_FAIL; }
    snprintf(resp, 6144, main_menu_html, common_css);
    httpd_resp_send(req, resp, HTTPD_RESP_USE_STRLEN);
    free(resp);
    return ESP_OK;
}

/* =============================================================================
 *  GET /config  — WiFi scan list + SSID/password form
 * =============================================================================*/
esp_err_t handler_config_get(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    char *resp = malloc(10240);
    if (!resp) { httpd_resp_send_500(req); return ESP_FAIL; }

    int len = snprintf(resp, 10240, wifi_scan_html_start, common_css);

    /* WiFi scan */
    wifi_scan_config_t scan_cfg = {0};
    esp_wifi_scan_start(&scan_cfg, true);

    uint16_t ap_count = 0;
    esp_wifi_scan_get_ap_num(&ap_count);

    if (ap_count > 0) {
        wifi_ap_record_t *ap_list =
            malloc(sizeof(wifi_ap_record_t) * ap_count);
        if (ap_list) {
            esp_wifi_scan_get_ap_records(&ap_count, ap_list);
            for (int i = 0; i < ap_count && i < 15; i++) {
                const char *lock = (ap_list[i].authmode != WIFI_AUTH_OPEN)
                                   ? "&#128274;" : "";
                int rssi = ap_list[i].rssi;
                const char *sig =
                    (rssi > -60) ? "&#9602;&#9604;&#9606;&#9608;" :
                    (rssi > -70) ? "&#9602;&#9604;&#9606;"        :
                    (rssi > -80) ? "&#9602;&#9604;"               :
                                    "&#9602;";
                char item[300];
                snprintf(item, sizeof(item),
                    "<li class='network-item' onclick='selectNetwork(\"%s\")'>"
                    "<span class='network-name'>%s</span>"
                    "<span>%s %s</span></li>",
                    (char *)ap_list[i].ssid,
                    (char *)ap_list[i].ssid,
                    lock, sig);
                if (len + (int)strlen(item) < 10240 - 1000) {
                    strncat(resp + len, item, 10240 - len - 1);
                    len = (int)strlen(resp);
                }
            }
            free(ap_list);
        }
    }

    if (len + (int)strlen(wifi_scan_html_end) < 10240)
        strncat(resp + len, wifi_scan_html_end, 10240 - len - 1);

    httpd_resp_send(req, resp, HTTPD_RESP_USE_STRLEN);
    free(resp);
    return ESP_OK;
}

/* =============================================================================
 *  GET /device_config  — Device parameter form
 * =============================================================================*/
esp_err_t handler_device_config_get(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    char *resp = malloc(6144);
    if (!resp) { httpd_resp_send_500(req); return ESP_FAIL; }
    snprintf(resp, 6144, device_config_html, common_css);
    httpd_resp_send(req, resp, HTTPD_RESP_USE_STRLEN);
    free(resp);
    return ESP_OK;
}

/* =============================================================================
 *  GET /info
 * =============================================================================*/
esp_err_t handler_info_get(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    char *resp = malloc(6144);
    if (!resp) { httpd_resp_send_500(req); return ESP_FAIL; }
    snprintf(resp, 6144, info_html, common_css);
    httpd_resp_send(req, resp, HTTPD_RESP_USE_STRLEN);
    free(resp);
    return ESP_OK;
}

/* =============================================================================
 *  GET /exit
 * =============================================================================*/
esp_err_t handler_exit_get(httpd_req_t *req)
{
    httpd_resp_send(req,
        "<html><body><h2>Exiting...</h2>"
        "<script>window.close();</script></body></html>",
        HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

/* =============================================================================
 *  POST /save_wifi  — Save WiFi credentials and restart
 * =============================================================================*/
esp_err_t handler_save_wifi_post(httpd_req_t *req)
{
    char buf[512] = {0};
    int  len = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (len <= 0) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Recv error");
        return ESP_FAIL;
    }
    buf[len] = '\0';

    char ssid[33] = {0};
    char pass[64] = {0};

    char *token = strtok(buf, "&");
    while (token) {
        char *eq = strchr(token, '=');
        if (eq) {
            *eq = '\0';
            char val[64] = {0};
            url_decode(val, eq + 1);
            if      (!strcmp(token, "ssid"))     strncpy(ssid, val, sizeof(ssid) - 1);
            else if (!strcmp(token, "password")) strncpy(pass, val, sizeof(pass) - 1);
        }
        token = strtok(NULL, "&");
    }

    ESP_LOGI(TAG, "Saving WiFi SSID: [%s]", ssid);

    wifi_config_t cfg = {0};
    strncpy((char *)cfg.sta.ssid,     ssid, sizeof(cfg.sta.ssid)     - 1);
    strncpy((char *)cfg.sta.password, pass, sizeof(cfg.sta.password) - 1);

    esp_wifi_set_storage(WIFI_STORAGE_FLASH);
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &cfg);

    httpd_resp_send(req,
        "<html><body><h2>WiFi Saved!</h2>"
        "<p>Device will restart and connect...</p></body></html>",
        HTTPD_RESP_USE_STRLEN);

    vTaskDelay(pdMS_TO_TICKS(2000));
    esp_restart();
    return ESP_OK;
}

/* =============================================================================
 *  POST /save_device  — Save device params to NVS
 * =============================================================================*/
esp_err_t handler_save_device_post(httpd_req_t *req)
{
    char buf[512] = {0};
    int  len = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (len <= 0) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Recv error");
        return ESP_FAIL;
    }
    buf[len] = '\0';

    char dev[20]={0}, tok[20]={0}, s1[20]={0}, s2[20]={0}, s3[20]={0};

    char *token = strtok(buf, "&");
    while (token) {
        char *eq = strchr(token, '=');
        if (eq) {
            *eq = '\0';
            char val[64] = {0};
            url_decode(val, eq + 1);
            if      (!strcmp(token, "device_id"))  strncpy(dev, val, sizeof(dev) - 1);
            else if (!strcmp(token, "token_id"))   strncpy(tok, val, sizeof(tok) - 1);
            else if (!strcmp(token, "slave_id1"))  strncpy(s1,  val, sizeof(s1)  - 1);
            else if (!strcmp(token, "slave_id2"))  strncpy(s2,  val, sizeof(s2)  - 1);
            else if (!strcmp(token, "slave_id3"))  strncpy(s3,  val, sizeof(s3)  - 1);
        }
        token = strtok(NULL, "&");
    }

    ESP_LOGI(TAG, "Saving device: dev=%s tok=%s s1=%s s2=%s s3=%s",
             dev, tok, s1, s2, s3);

    nvs_save_parameters(dev, tok, s1, s2, s3);

    /* Refresh globals immediately */
    strncpy(g_deviceid, dev, sizeof(g_deviceid) - 1);
    strncpy(g_tokenid,  tok, sizeof(g_tokenid)  - 1);
    strncpy(g_slaveid1, s1,  sizeof(g_slaveid1) - 1);
    strncpy(g_slaveid2, s2,  sizeof(g_slaveid2) - 1);
    strncpy(g_slaveid3, s3,  sizeof(g_slaveid3) - 1);

    httpd_resp_send(req,
        "<html><body><h2>Saved Successfully!</h2>"
        "<a href='/'><button style='padding:15px;background:#2196F3;"
        "color:white;border:none;border-radius:4px;"
        "font-size:16px;cursor:pointer;'>"
        "Back to Menu</button></a></body></html>",
        HTTPD_RESP_USE_STRLEN);

    return ESP_OK;
}

/* =============================================================================
 *  Captive portal redirect
 *  Handles: /generate_204  /generate204  /hotspot-detect.html
 *           /ncsi.txt  /success.txt  /canonical.html  and other wildcards
 * =============================================================================*/
esp_err_t handler_captive_redirect(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Captive redirect: %s", req->uri);
    httpd_resp_set_status(req, "302 Temporary Redirect");
    httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
    httpd_resp_send(req, NULL, 0);
    return ESP_OK;
}

esp_err_t handler_wildcard(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Wildcard: %s", req->uri);
    return handler_captive_redirect(req);
}
