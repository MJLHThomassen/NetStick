#include "settings.h"

#include <esp_log.h>
#include <nvs.h>
#include <nvs_flash.h>

static const char* TAG = "settings";

// NVS (non-volatile storage) is the part of ESP-IDF that saves values in flash.
static nvs_handle_t s_nvs;

// Set by a factory reset. Otherwise pairing that is still busy could save the server again.
static volatile bool s_is_reset;

// Everything that a factory reset removes. Wi-Fi is last, so if the stick opens its setup
// network after a power cut, the rest is gone too.
static const char* const USER_KEYS[] = {
    SETTINGS_KEY_ACCESS_KEY,
    SETTINGS_KEY_TOKEN,
    SETTINGS_KEY_SERVER,
    SETTINGS_KEY_SECURE_SERVER,
    SETTINGS_KEY_CERTIFICATE,
    SETTINGS_KEY_STICK_NAME,
    SETTINGS_KEY_NEW_CODE,
    SETTINGS_KEY_NEW_SERVER,
    SETTINGS_KEY_NEW_CERTIFICATE,
    SETTINGS_KEY_HOSTNAME,
    SETTINGS_KEY_LAST_IP,
    SETTINGS_KEY_SCREEN,
    SETTINGS_KEY_FIRMWARE_STATE,
    SETTINGS_KEY_FIRMWARE_TASK,
    SETTINGS_KEY_FIRMWARE_VERSION,
    SETTINGS_KEY_FIRMWARE_ERROR,
    SETTINGS_KEY_WIFI_PASSWORD,
    SETTINGS_KEY_WIFI_NAME,
};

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

    if (s_is_reset)
    {
        return false;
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

bool settings_factory_reset(void)
{
    s_is_reset = true;
    bool ok = true;

    for (size_t i = 0; i < sizeof(USER_KEYS) / sizeof(USER_KEYS[0]); i++)
    {
        ok = settings_remove(USER_KEYS[i]) && ok;
    }

    return ok;
}
