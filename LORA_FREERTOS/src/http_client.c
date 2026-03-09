/*
 * =============================================================================
 *  http_client.c  —  HTTP GET/POST to qbitronics server + FreeRTOS tasks
 * =============================================================================
 */

#include "http_client.h"
#include "app_config.h"

#include <stdio.h>
#include <string.h>
#include "esp_http_client.h"
#include "esp_log.h"
#include "driver/gpio.h"

static const char *TAG = "HTTP_CLI";

static char s_resp_buf[2048] = {0};
static int  s_resp_len       = 0;

static esp_err_t http_event_cb(esp_http_client_event_t *evt)
{
    if (evt->event_id == HTTP_EVENT_ON_DATA) {
        int n = evt->data_len;
        if (s_resp_len + n < (int)sizeof(s_resp_buf) - 1) {
            memcpy(s_resp_buf + s_resp_len, evt->data, n);
            s_resp_len += n;
            s_resp_buf[s_resp_len] = '\0';
        }
    }
    return ESP_OK;
}

/* =============================================================================
 *  compareid  — round-robin over comparev1..comparev8.php
 * =============================================================================*/
int compareid(const char *slaveT)
{
    if (!slaveT || strlen(slaveT) == 0) return -1;

    g_val++;
    if (g_val > 8) g_val = 1;

    char url[256];
    snprintf(url, sizeof(url),
             "%s/Lorawan24/motorlora/comparev%d.php?"
             "deviceid=%s&tokenid=%s&sid=%s",
             SERVER_HOST, g_val, g_deviceid, g_tokenid, slaveT);

    ESP_LOGI(TAG, "compareid: %s", url);

    s_resp_len = 0;
    esp_http_client_config_t cfg = {
        .url = url, .event_handler = http_event_cb, .timeout_ms = 8000
    };
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    int code = -1;
    if (esp_http_client_perform(c) == ESP_OK)
        code = esp_http_client_get_status_code(c);
    esp_http_client_cleanup(c);

    ESP_LOGI(TAG, "compareid -> %d", code);
    vTaskDelay(pdMS_TO_TICKS(3000));
    return code;
}

/* =============================================================================
 *  wait_for_internet
 * =============================================================================*/
void wait_for_internet(const char *slaveT)
{
    while (1) {
        EventBits_t bits = xEventGroupGetBits(wifi_event_group);
        if (bits & WIFI_CONNECTED_BIT) {
            if (compareid(slaveT) == 200) {
                xEventGroupSetBits(wifi_event_group, INTERNET_OK_BIT);
                ESP_LOGI(TAG, "Internet OK.");
                break;
            }
            gpio_set_level(SIG_PIN, 1);
            vTaskDelay(pdMS_TO_TICKS(1000));
            gpio_set_level(SIG_PIN, 0);
            ESP_LOGW(TAG, "No internet. Retrying...");
        } else {
            ESP_LOGW(TAG, "WiFi not connected. Waiting...");
            vTaskDelay(pdMS_TO_TICKS(2000));
        }
    }
}

/* =============================================================================
 *  readServer
 * =============================================================================*/
bool readServer(const char *sl, server_payload_t *out)
{
    if (!sl || strlen(sl) == 0) return false;

    wait_for_internet(sl);
    gpio_set_level(LED_PIN, 1);

    char url[256];
    snprintf(url, sizeof(url),
             "%s/Lorawan24/motorlora/readvalve8.php?"
             "deviceid=%s&tokenid=%s&sid=%s",
             SERVER_HOST, g_deviceid, g_tokenid, sl);

    s_resp_len = 0;
    esp_http_client_config_t cfg = {
        .url = url, .event_handler = http_event_cb, .timeout_ms = 8000
    };
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    int code = -1;
    if (esp_http_client_perform(c) == ESP_OK)
        code = esp_http_client_get_status_code(c);
    esp_http_client_cleanup(c);

    gpio_set_level(LED_PIN, 0);

    if (code != 200 || s_resp_len == 0) {
        ESP_LOGW(TAG, "readServer failed: HTTP %d", code);
        return false;
    }

    const char *payload = s_resp_buf;
    if ((int)strlen(payload) < 17 || payload[16] != '#') {
        ESP_LOGW(TAG, "Unexpected payload format");
        return false;
    }

    /* Parse '*' delimited fields — exact same order as Arduino */
    #define NEXT_FIELD(dst, ptr, delim) do {            \
        char *_e = strchr((ptr), (delim));              \
        if (_e) {                                        \
            size_t _n = (size_t)(_e - (ptr));           \
            if (_n >= sizeof(dst)) _n = sizeof(dst)-1;  \
            memcpy((dst), (ptr), _n);                   \
            (dst)[_n] = '\0';                           \
            (ptr) = _e + 1;                             \
        }                                               \
    } while(0)

    char buf[2048]; strncpy(buf, payload, sizeof(buf)-1); buf[sizeof(buf)-1]='\0';
    char *p = buf;
    char tmp[64] = {0};

    NEXT_FIELD(tmp,       p, '*');   /* state0 — discard */
    NEXT_FIELD(out->v[0], p, '*');   /* v1  */
    NEXT_FIELD(out->vs[0],p, '*');   /* vs1 */
    NEXT_FIELD(out->TR,   p, '*');   /* TR  */

    NEXT_FIELD(tmp, p, '*');         /* "BWHR:BWMIN:BWSEC" block */
    { char bw[32]; strncpy(bw,tmp,sizeof(bw)-1);
      char *bp=bw;
      NEXT_FIELD(out->bwhr, bp, ':');
      NEXT_FIELD(out->bwmin,bp, ':');
      strncpy(out->bwsec, bp, sizeof(out->bwsec)-1); }

    for (int i = 1; i < 8; i++) {
        NEXT_FIELD(out->v[i],  p, '*');
        NEXT_FIELD(out->vs[i], p, '*');
    }

    #undef NEXT_FIELD

    if      (strcmp(sl, g_slaveid1)==0) out->slread = 'A';
    else if (strcmp(sl, g_slaveid2)==0) out->slread = 'B';
    else if (strcmp(sl, g_slaveid3)==0) out->slread = 'C';
    else                                out->slread = '?';

    ESP_LOGI(TAG, "readServer slave=%c v[0]=%s vs[0]=%s bwmin=%s",
             out->slread, out->v[0], out->vs[0], out->bwmin);
    return true;
}

/* =============================================================================
 *  build_lora_tx_buf  — exact same byte string as Arduino Serial2.print()
 * =============================================================================*/
int build_lora_tx_buf(char *buf, size_t buf_len,
                      char slread, const server_payload_t *sp)
{
    return snprintf(buf, buf_len,
        "%c%s*%s*%s*%s*%s*%s*%s*%s*%s*%s*%s*%s*%s*%s*%s*%s*%s*",
        slread,
        sp->v[0], sp->vs[0], sp->v[1], sp->vs[1],
        sp->v[2], sp->vs[2], sp->v[3], sp->vs[3],
        sp->v[4], sp->vs[4], sp->v[5], sp->vs[5],
        sp->v[6], sp->vs[6], sp->v[7], sp->vs[7],
        sp->bwmin);
}

/* =============================================================================
 *  updateServer  — HTTP POST ACK data, exact Arduino URL format
 * =============================================================================*/
void updateServer(const ack_data_t *ack)
{
    const char *sid = "";
    if      (ack->SID == 'A') sid = g_slaveid1;
    else if (ack->SID == 'B') sid = g_slaveid2;
    else if (ack->SID == 'C') sid = g_slaveid3;
    else return;

    char url[512];
    snprintf(url, sizeof(url),
             "%s/Lorawan24/motorlora/v_update.php?"
             "deviceid=%s&tokenid=%s&sid=%s&allvalve=1"
             "&ack1=%s&ack2=%s&ack3=%s&ack4=%s"
             "&ack5=%s&ack6=%s&ack7=%s&ack8=%s",
             SERVER_HOST, g_deviceid, g_tokenid, sid,
             ack->vack[0], ack->vack[1], ack->vack[2], ack->vack[3],
             ack->vack[4], ack->vack[5], ack->vack[6], ack->vack[7]);

    ESP_LOGI(TAG, "updateServer: %s", url);

    esp_http_client_config_t cfg = {
        .url = url, .method = HTTP_METHOD_POST, .timeout_ms = 8000
    };
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    esp_http_client_set_header(c, "Content-Type", "text/plain");
    esp_http_client_set_post_field(c, "", 0);

    if (esp_http_client_perform(c) == ESP_OK)
        ESP_LOGI(TAG, "updateServer response: %d",
                 esp_http_client_get_status_code(c));
    else
        ESP_LOGE(TAG, "updateServer failed");

    esp_http_client_cleanup(c);
    vTaskDelay(pdMS_TO_TICKS(100));
}

/* =============================================================================
 *  server_poll_task  — polls all 3 slaves, 8 iterations each
 * =============================================================================*/
void server_poll_task(void *pvParam)
{
    ESP_LOGI(TAG, "server_poll_task started");
    wait_for_internet(g_slaveid1);

    const char *slaves[3] = { g_slaveid1, g_slaveid2, g_slaveid3 };

    while (1) {
        for (int si = 0; si < 3; si++) {
            if (strlen(slaves[si]) == 0) continue;

            for (int k = 0; k < 8; k++) {
                server_payload_t sp = {0};
                if (!readServer(slaves[si], &sp)) continue;

                int pidx = sp.slread - 'A';
                if (pidx < 0 || pidx > 2) continue;

                bool changed = false;
                if (!g_prev[pidx].initialised) {
                    changed = true;
                } else {
                    for (int vi = 0; vi < 8; vi++) {
                        if (strcmp(sp.vs[vi], g_prev[pidx].vs[vi]) != 0) {
                            changed = true; break;
                        }
                    }
                    if (!changed &&
                        strcmp(sp.bwmin, g_prev[pidx].bwmin) != 0)
                        changed = true;
                }

                tx_job_t job = {0};
                job.slread  = sp.slread;
                job.changed = changed;

                if (changed) {
                    build_lora_tx_buf(job.tx_buf, sizeof(job.tx_buf),
                                      sp.slread, &sp);
                    for (int vi = 0; vi < 8; vi++)
                        strncpy(g_prev[pidx].vs[vi], sp.vs[vi],
                                sizeof(g_prev[pidx].vs[vi]) - 1);
                    strncpy(g_prev[pidx].bwmin, sp.bwmin,
                            sizeof(g_prev[pidx].bwmin) - 1);
                    g_prev[pidx].initialised = true;
                } else {
                    job.tx_buf[0] = (char)(sp.slread + 32); /* 'A'->'a' */
                    job.tx_buf[1] = '\0';
                }

                if (xQueueSend(poll_queue, &job,
                               pdMS_TO_TICKS(1000)) != pdTRUE)
                    ESP_LOGW(TAG, "poll_queue full — dropping");
            }
        }
    }
}

/* =============================================================================
 *  server_update_task  — receives ACK, calls updateServer
 * =============================================================================*/
void server_update_task(void *pvParam)
{
    ESP_LOGI(TAG, "server_update_task started");
    ack_data_t ack;
    while (1) {
        if (xQueueReceive(update_queue, &ack, portMAX_DELAY) == pdTRUE)
            updateServer(&ack);
    }
}
