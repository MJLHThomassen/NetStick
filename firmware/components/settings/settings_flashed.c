#include "settings_flashed.h"

#include <stdbool.h>
#include <stdlib.h>

#include <cJSON.h>
#include <esp_log.h>
#include <esp_partition.h>

#include "settings.h"

#define PARTITION_NAME "server"

static const char* TAG = "settings";

/**
 * @brief Read the JSON from the partition.
 *
 * @return NULL if there is none. Free it with cJSON_Delete().
 */
static cJSON* read_json(const esp_partition_t* partition)
{
    // One more byte than the partition. calloc() makes it '\0', so the text always has an end.
    char* text = calloc(1, partition->size + 1);
    cJSON* json = NULL;

    if (text != NULL && esp_partition_read(partition, 0, text, partition->size) == ESP_OK)
    {
        json = cJSON_Parse(text); // this fails if the partition is empty
    }

    free(text);
    return json;
}

static bool save_text(const cJSON* json, const char* name, const char* key)
{
    const char* value = cJSON_GetStringValue(cJSON_GetObjectItem(json, name));
    return settings_save(key, value != NULL ? value : "");
}

/**
 * @brief Save the Wi-Fi network, if the user entered one in the dashboard.
 */
static bool save_wifi(const cJSON* json)
{
    const char* name = cJSON_GetStringValue(cJSON_GetObjectItem(json, "wifiName"));
    if (name == NULL || name[0] == '\0')
    {
        return true; // keep the saved network, or let the user choose one on the setup page
    }

    return settings_save(SETTINGS_KEY_WIFI_NAME, name) &&
           save_text(json, "wifiPassword", SETTINGS_KEY_WIFI_PASSWORD);
}

/**
 * @brief Save the server. The code comes last, because the stick starts to pair when there is one.
 */
static bool save_server(const cJSON* json)
{
    return save_text(json, "server", SETTINGS_KEY_NEW_SERVER) &&
           save_text(json, "certificate", SETTINGS_KEY_NEW_CERTIFICATE) &&
           save_text(json, "name", SETTINGS_KEY_STICK_NAME) &&
           save_text(json, "code", SETTINGS_KEY_NEW_CODE);
}

void settings_flashed_use(void)
{
    char token[SETTINGS_TOKEN_SIZE];
    if (settings_read(SETTINGS_KEY_TOKEN, token, sizeof(token)))
    {
        return;
    }

    const esp_partition_t* partition = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, PARTITION_NAME
    );
    if (partition == NULL)
    {
        return; // the firmware came over Wi-Fi, and the partitions are still the old ones
    }

    cJSON* json = read_json(partition);
    if (json == NULL)
    {
        return;
    }

    // The code only works once, so don't keep it here. After a power cut before this, the stick
    // does it all again.
    if (save_wifi(json) && save_server(json))
    {
        ESP_LOGI(TAG, "using the server that came with the firmware");
        esp_partition_erase_range(partition, 0, partition->size);
    }

    cJSON_Delete(json);
}
