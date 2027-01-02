#include "settings.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <nvs.h>
#include <nvs_flash.h>

#include "settings_cipher.h"

// The longest secret setting, encrypted.
#define MAX_SECRET_SIZE (SETTINGS_TOKEN_SIZE + SETTINGS_CIPHER_EXTRA_SIZE)

static const char* TAG = "settings";

// NVS (non-volatile storage) is the part of ESP-IDF that saves values in flash.
static nvs_handle_t s_nvs;

// Set by a factory reset. Otherwise pairing that is still busy could save the server again.
static volatile bool s_is_reset;

// Only one task can change settings at a time.
static SemaphoreHandle_t s_lock;

// These are encrypted. An encrypted setting has another key in NVS, see get_secret_key().
static const char* const SECRET_KEYS[] = {
    SETTINGS_KEY_WIFI_PASSWORD,
    SETTINGS_KEY_TOKEN,
    SETTINGS_KEY_ACCESS_KEY,
    SETTINGS_KEY_NEW_CODE,
};
#define SECRET_KEY_COUNT (sizeof(SECRET_KEYS) / sizeof(SECRET_KEYS[0]))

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
    // With PURGE, a setting that is removed is also wiped from the flash.
    ESP_ERROR_CHECK(nvs_open("netstick", NVS_READWRITE_PURGE, &s_nvs));

    s_lock = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_lock != NULL ? ESP_OK : ESP_ERR_NO_MEM);

    settings_cipher_start();
}

// ---- Secret settings

static bool is_secret(const char* key)
{
    for (size_t i = 0; i < SECRET_KEY_COUNT; i++)
    {
        if (strcmp(key, SECRET_KEYS[i]) == 0)
        {
            return true;
        }
    }

    return false;
}

/**
 * @brief Get the key in NVS for the encrypted version of a setting, like "x_pass".
 */
static void get_secret_key(const char* key, char secret_key[NVS_KEY_NAME_MAX_SIZE])
{
    snprintf(secret_key, NVS_KEY_NAME_MAX_SIZE, "x_%s", key);
}

static bool read_secret(const char* key, char* value, size_t size)
{
    char secret_key[NVS_KEY_NAME_MAX_SIZE];
    get_secret_key(key, secret_key);

    uint8_t data[MAX_SECRET_SIZE];
    size_t data_size = sizeof(data);
    return nvs_get_blob(s_nvs, secret_key, data, &data_size) == ESP_OK &&
           settings_cipher_decrypt(key, data, data_size, value, size);
}

static bool save_secret(const char* key, const char* value)
{
    uint8_t data[MAX_SECRET_SIZE];
    if (strlen(value) >= SETTINGS_TOKEN_SIZE)
    {
        return false;
    }

    size_t data_size = settings_cipher_encrypt(key, value, data);
    if (data_size == 0)
    {
        return false;
    }

    char secret_key[NVS_KEY_NAME_MAX_SIZE];
    get_secret_key(key, secret_key);
    return commit_change(key, nvs_set_blob(s_nvs, secret_key, data, data_size));
}

// ---- One setting. The caller has the lock.

/**
 * @brief Remove a value from NVS.
 *
 * @return true if it is gone, also if it was already gone
 */
static bool remove_value(const char* key)
{
    esp_err_t result = nvs_erase_key(s_nvs, key);
    return result == ESP_ERR_NVS_NOT_FOUND || commit_change(key, result);
}

static bool remove_setting(const char* key)
{
    if (is_secret(key))
    {
        char secret_key[NVS_KEY_NAME_MAX_SIZE];
        get_secret_key(key, secret_key);
        if (!remove_value(secret_key))
        {
            return false;
        }
    }

    return remove_value(key);
}

/**
 * @brief Save a setting, and encrypt it if it is secret.
 *
 * The readable version is removed after the encrypted one is saved. So after a power cut there is
 * always at least one of them.
 */
static bool save_setting(const char* key, const char* value)
{
    if (is_secret(key) && settings_cipher_is_ready())
    {
        return save_secret(key, value) && remove_value(key);
    }

    return commit_change(key, nvs_set_str(s_nvs, key, value));
}

/**
 * @brief Encrypt a setting that is still readable in the flash.
 */
static bool protect_setting(const char* key)
{
    char value[SETTINGS_TOKEN_SIZE];
    size_t size = sizeof(value);
    if (nvs_get_str(s_nvs, key, value, &size) != ESP_OK)
    {
        return true; // there is no readable version
    }

    // Only remove the readable version if the encrypted one really works.
    char check[SETTINGS_TOKEN_SIZE];
    return save_secret(key, value) && read_secret(key, check, sizeof(check)) &&
           strcmp(value, check) == 0 && remove_value(key);
}

// ---- Functions for other components

bool settings_read(const char* key, char* value, size_t size)
{
    // A readable version is the newest one: it is removed when the encrypted one is saved.
    size_t length = size;
    if (nvs_get_str(s_nvs, key, value, &length) == ESP_OK && value[0] != '\0')
    {
        return true;
    }

    if (is_secret(key) && read_secret(key, value, size) && value[0] != '\0')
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

    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool ok = !s_is_reset && save_setting(key, value);
    xSemaphoreGive(s_lock);
    return ok;
}

bool settings_remove(const char* key)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool ok = remove_setting(key);
    xSemaphoreGive(s_lock);
    return ok;
}

void settings_protect(void)
{
    static bool s_is_done;

    if (s_is_done || !settings_cipher_make_key())
    {
        return;
    }

    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool ok = !s_is_reset;
    for (size_t i = 0; i < SECRET_KEY_COUNT && ok; i++)
    {
        ok = protect_setting(SECRET_KEYS[i]);
    }

    // Also wipe what was removed before, like an old password.
    s_is_done = ok && nvs_purge_all(s_nvs) == ESP_OK;
    xSemaphoreGive(s_lock);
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
