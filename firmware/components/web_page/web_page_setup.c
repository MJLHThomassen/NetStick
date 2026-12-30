#include "web_page_setup.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "network.h"
#include "network_scan.h"
#include "settings.h"
#include "storage.h"
#include "web_page_access.h"
#include "web_page_json.h"
#include "web_page_pairing.h"

#define RESTART_STACK_SIZE 2048
#define RESTART_PRIORITY   5
#define RESTART_DELAY_MS   1500 // time to send the answer
#define MAX_NETWORKS       20

static bool is_allowed(httpd_req_t* request)
{
    return network_get_state() == NETWORK_STATE_SETUP || web_page_access_is_given(request);
}

static esp_err_t send_not_allowed(httpd_req_t* request)
{
    return web_page_json_send_error(
        request, WEB_PAGE_JSON_FORBIDDEN, "Press the button on the stick first."
    );
}

/**
 * @brief Check if the user also wants to pair the stick, or only wants to change the Wi-Fi.
 */
static bool wants_pairing(const cJSON* json)
{
    bool has_code = web_page_json_get_text(json, "code")[0] != '\0';
    bool keeps_pairing = cJSON_IsTrue(cJSON_GetObjectItem(json, "keepPairing"));
    return has_code || !keeps_pairing;
}

/**
 * @brief Save everything from the setup page.
 *
 * @return NULL if it worked, or a message for the user
 */
static const char* save_setup(const cJSON* json)
{
    const char* name = web_page_json_get_text(json, "ssid");
    const char* password = web_page_json_get_text(json, "pass");

    if (name[0] == '\0' || strlen(name) >= SETTINGS_WIFI_NAME_SIZE)
    {
        return "Choose a Wi-Fi network.";
    }

    if (strlen(password) >= SETTINGS_WIFI_PASSWORD_SIZE)
    {
        return "The Wi-Fi password is too long.";
    }

    if (wants_pairing(json))
    {
        const char* problem = web_page_pairing_save(json);
        if (problem != NULL)
        {
            return problem;
        }
    }

    if (!settings_save(SETTINGS_KEY_WIFI_NAME, name) ||
        !settings_save(SETTINGS_KEY_WIFI_PASSWORD, password))
    {
        return "The stick can't save this.";
    }

    return NULL;
}

static void restart_task(void* argument)
{
    vTaskDelay(pdMS_TO_TICKS(RESTART_DELAY_MS));
    storage_restart_when_safe();
}

static cJSON* make_network_json(const network_scan_result_t* network)
{
    cJSON* json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "ssid", network->name);
    cJSON_AddNumberToObject(json, "rssi", network->signal_dbm);
    cJSON_AddBoolToObject(json, "open", network->is_open);
    return json;
}

esp_err_t web_page_setup_handle_get_networks(httpd_req_t* request)
{
    if (!is_allowed(request))
    {
        return send_not_allowed(request);
    }

    cJSON* json = cJSON_CreateArray();
    network_scan_result_t* networks = calloc(MAX_NETWORKS, sizeof(*networks));

    if (networks != NULL)
    {
        int count = network_scan_run(networks, MAX_NETWORKS);
        for (int i = 0; i < count; i++)
        {
            cJSON_AddItemToArray(json, make_network_json(&networks[i]));
        }
    }

    free(networks);
    return web_page_json_send(request, json);
}

esp_err_t web_page_setup_handle_post(httpd_req_t* request)
{
    if (!is_allowed(request))
    {
        return send_not_allowed(request);
    }

    cJSON* json = web_page_json_receive(request);
    if (json == NULL)
    {
        return ESP_OK; // the error is already sent
    }

    const char* problem = save_setup(json);
    cJSON_Delete(json);
    if (problem != NULL)
    {
        return web_page_json_send_error(request, WEB_PAGE_JSON_BAD_REQUEST, problem);
    }

    // Restart in another task, so that this one can send the answer first.
    xTaskCreate(restart_task, "restart", RESTART_STACK_SIZE, NULL, RESTART_PRIORITY, NULL);
    return web_page_json_send_ok(request);
}
