/*
 * =============================================================================
 *  nvs_storage.c  —  NVS load / save / erase for device parameters
 * =============================================================================
 */

#include "nvs_storage.h"
#include "app_config.h"

#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"

static const char *TAG = "NVS";

void nvs_load_parameters(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "NVS open failed (first boot?). err=0x%x", err);
        return;
    }

    size_t len;

    len = sizeof(g_deviceid);  nvs_get_str(h, "device_id", g_deviceid, &len);
    len = sizeof(g_tokenid);   nvs_get_str(h, "token_id",  g_tokenid,  &len);
    len = sizeof(g_slaveid1);  nvs_get_str(h, "slave_id1", g_slaveid1, &len);
    len = sizeof(g_slaveid2);  nvs_get_str(h, "slave_id2", g_slaveid2, &len);
    len = sizeof(g_slaveid3);  nvs_get_str(h, "slave_id3", g_slaveid3, &len);

    nvs_close(h);

    ESP_LOGI(TAG, "Loaded -> dev=[%s] tok=[%s] s1=[%s] s2=[%s] s3=[%s]",
             g_deviceid, g_tokenid, g_slaveid1, g_slaveid2, g_slaveid3);
}

void nvs_save_parameters(const char *dev, const char *tok,
                          const char *s1,  const char *s2,
                          const char *s3)
{
    nvs_handle_t h;
    ESP_ERROR_CHECK(nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h));
    nvs_set_str(h, "device_id", dev);
    nvs_set_str(h, "token_id",  tok);
    nvs_set_str(h, "slave_id1", s1);
    nvs_set_str(h, "slave_id2", s2);
    nvs_set_str(h, "slave_id3", s3);
    nvs_commit(h);
    nvs_close(h);
    ESP_LOGI(TAG, "Parameters saved.");
}

void nvs_erase_parameters(void)
{
    nvs_handle_t h;
    ESP_ERROR_CHECK(nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h));
    nvs_erase_all(h);
    nvs_commit(h);
    nvs_close(h);
    ESP_LOGI(TAG, "Parameters erased.");
}
