#include "sync_about.h"

#include <stdint.h>

#include <cJSON.h>
#include <esp_app_desc.h>
#include <esp_timer.h>
#include <sdkconfig.h>

#include "network.h"
#include "screen.h"
#include "screen_settings_json.h"
#include "server_client.h"
#include "settings.h"
#include "sync_path.h"

#define US_PER_SECOND      1000000LL
#define WAIT_AFTER_ERROR_S 3600 // an older server doesn't know this request
#define NOTHING_SENT       0

static uint64_t s_sent_hash = NOTHING_SENT; // the hash of what the server has
static int64_t s_retry_at_us;

/**
 * @brief Make the text with all settings.
 *
 * @return The text, or NULL if there is no memory. Free it with cJSON_free().
 */
static char* make_text(void)
{
    char name[SETTINGS_STICK_NAME_SIZE];
    settings_read(SETTINGS_KEY_STICK_NAME, name, sizeof(name));
    char ip[NETWORK_IP_SIZE];
    network_get_ip(ip, sizeof(ip));

    cJSON* json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "name", name);
    cJSON_AddStringToObject(json, "hostname", network_get_hostname());
    cJSON_AddStringToObject(json, "ip", ip);
    cJSON* screen = screen_is_available() ? screen_settings_to_json() : cJSON_CreateNull();
    cJSON_AddItemToObject(json, "screen", screen);

    // Without this, the server says that the stick needs the cable for new firmware.
    cJSON* firmware = cJSON_AddObjectToObject(json, "firmware");
    cJSON_AddStringToObject(firmware, "board", CONFIG_NETSTICK_BOARD_ID);
    cJSON_AddStringToObject(firmware, "version", esp_app_get_description()->version);

    char* text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    return text;
}

static void send_text(const char* text)
{
    const uint64_t hash = sync_path_hash(text);
    if (hash == s_sent_hash)
    {
        return;
    }

    const server_client_request_t request = {
        .path = "/api/device/settings",
        .json = text,
        .expected_status = SERVER_CLIENT_NO_CONTENT,
    };
    int status = server_client_send(&request);

    if (status == SERVER_CLIENT_NO_CONTENT)
    {
        s_sent_hash = hash;
    }
    else if (status != SERVER_CLIENT_NO_ANSWER)
    {
        s_retry_at_us = esp_timer_get_time() + WAIT_AFTER_ERROR_S * US_PER_SECOND;
    }
}

void sync_about_send(void)
{
    if (esp_timer_get_time() < s_retry_at_us)
    {
        return;
    }

    char* text = make_text();
    if (text != NULL)
    {
        send_text(text);
        cJSON_free(text);
    }
}

void sync_about_reset(void)
{
    s_sent_hash = NOTHING_SENT;
    s_retry_at_us = 0;
}
