#include "web_page_access.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <cJSON.h>
#include <esp_random.h>
#include <esp_timer.h>

#include "screen.h"
#include "settings.h"
#include "web_page.h"
#include "web_page_json.h"

#define US_PER_SECOND  1000000LL
#define ALLOW_ACCESS_S 60
#define KEY_BYTE_COUNT 16
#define HEADER_START   "Bearer "
#define HEADER_SIZE    (sizeof(HEADER_START) + SETTINGS_ACCESS_KEY_SIZE)

static volatile int64_t s_allowed_until_us;

/**
 * @brief Compare two texts. This always takes the same time.
 *
 * If it stopped at the first wrong letter, someone could measure how much of a key is right.
 */
static bool is_same_text(const char* a, const char* b)
{
    size_t length = strlen(a);
    if (length != strlen(b))
    {
        return false;
    }

    uint8_t difference = 0;
    for (size_t i = 0; i < length; i++)
    {
        difference |= (uint8_t)(a[i] ^ b[i]);
    }

    return difference == 0;
}

/**
 * @brief Read the key from the settings. Makes a new one if there is none.
 *
 * @return false if a new key can't be saved
 */
static bool get_key(char key[SETTINGS_ACCESS_KEY_SIZE])
{
    if (settings_read(SETTINGS_KEY_ACCESS_KEY, key, SETTINGS_ACCESS_KEY_SIZE))
    {
        return true;
    }

    uint8_t bytes[KEY_BYTE_COUNT];
    esp_fill_random(bytes, sizeof(bytes));
    for (int i = 0; i < KEY_BYTE_COUNT; i++)
    {
        snprintf(&key[i * 2], 3, "%02x", bytes[i]);
    }

    return settings_save(SETTINGS_KEY_ACCESS_KEY, key);
}

void web_page_allow_access(void)
{
    s_allowed_until_us = esp_timer_get_time() + ALLOW_ACCESS_S * US_PER_SECOND;
    screen_show_access(ALLOW_ACCESS_S);
}

bool web_page_access_is_given(httpd_req_t* request)
{
    char key[SETTINGS_ACCESS_KEY_SIZE];
    char header[HEADER_SIZE];

    if (!settings_read(SETTINGS_KEY_ACCESS_KEY, key, sizeof(key)) ||
        httpd_req_get_hdr_value_str(request, "Authorization", header, sizeof(header)) != ESP_OK)
    {
        return false;
    }

    size_t start_length = strlen(HEADER_START);
    return strncmp(header, HEADER_START, start_length) == 0 &&
           is_same_text(&header[start_length], key);
}

bool web_page_access_is_given_in_cookie(httpd_req_t* request)
{
    char key[SETTINGS_ACCESS_KEY_SIZE];
    char cookie[SETTINGS_ACCESS_KEY_SIZE];
    size_t size = sizeof(cookie);

    return settings_read(SETTINGS_KEY_ACCESS_KEY, key, sizeof(key)) &&
           httpd_req_get_cookie_val(request, "key", cookie, &size) == ESP_OK &&
           is_same_text(cookie, key);
}

esp_err_t web_page_access_handle_post(httpd_req_t* request)
{
    cJSON* body = web_page_json_receive(request);
    if (body == NULL)
    {
        return ESP_OK; // the error is already sent
    }
    cJSON_Delete(body);

    if (esp_timer_get_time() >= s_allowed_until_us)
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_FORBIDDEN, "Press the button on the stick first."
        );
    }

    char key[SETTINGS_ACCESS_KEY_SIZE];
    if (!get_key(key))
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_FAILED, "The stick can't save this."
        );
    }

    s_allowed_until_us = 0; // every press is for one browser
    screen_show_access(0);

    cJSON* json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "key", key);
    return web_page_json_send(request, json);
}
