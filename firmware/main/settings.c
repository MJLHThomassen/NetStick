#include "settings.h"

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "settings";
static nvs_handle_t s_nvs;

void settings_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "settings can't be read, starting with empty ones");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(nvs_open("netstick", NVS_READWRITE, &s_nvs));
}

bool settings_get(const char *key, char *value, size_t size)
{
    if (nvs_get_str(s_nvs, key, value, &size) == ESP_OK && value[0]) {
        return true;
    }
    value[0] = '\0';
    return false;
}

bool settings_set(const char *key, const char *value)
{
    esp_err_t err = value && value[0] ? nvs_set_str(s_nvs, key, value) : nvs_erase_key(s_nvs, key);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return true;
    }
    if (err == ESP_OK) {
        err = nvs_commit(s_nvs);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "can't save %s: %s", key, esp_err_to_name(err));
    }
    return err == ESP_OK;
}
