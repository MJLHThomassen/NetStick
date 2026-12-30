#include "settings.h"

#include <esp_log.h>
#include <nvs.h>
#include <nvs_flash.h>

static const char* TAG = "settings";

// NVS (non-volatile storage) is the part of ESP-IDF that saves values in flash.
static nvs_handle_t s_nvs;

/**
 * @brief Make the last change permanent.
 */
static bool commit_change(const char* key, esp_err_t result)
{
    if (result == ESP_OK)
    {
        result = nvs_commit(s_nvs);
    }

    if (result != ESP_OK)
    {
        ESP_LOGE(TAG, "can't save %s: %s", key, esp_err_to_name(result));
        return false;
    }

    return true;
}

void settings_start(void)
{
    esp_err_t result = nvs_flash_init();

    if (result == ESP_ERR_NVS_NO_FREE_PAGES || result == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_LOGW(TAG, "settings can't be read, starting with empty ones");
        ESP_ERROR_CHECK(nvs_flash_erase());
        result = nvs_flash_init();
    }

    ESP_ERROR_CHECK(result);
    ESP_ERROR_CHECK(nvs_open("netstick", NVS_READWRITE, &s_nvs));
}

bool settings_read(const char* key, char* value, size_t size)
{
    if (nvs_get_str(s_nvs, key, value, &size) == ESP_OK && value[0] != '\0')
    {
        return true;
    }

    value[0] = '\0';
    return false;
}

bool settings_save(const char* key, const char* value)
{
    if (value[0] == '\0')
    {
        return settings_remove(key);
    }

    return commit_change(key, nvs_set_str(s_nvs, key, value));
}

bool settings_remove(const char* key)
{
    esp_err_t result = nvs_erase_key(s_nvs, key);

    if (result == ESP_ERR_NVS_NOT_FOUND)
    {
        return true; // it was already gone
    }

    return commit_change(key, result);
}
