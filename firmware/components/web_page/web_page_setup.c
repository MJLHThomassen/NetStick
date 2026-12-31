#include "web_page_setup.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "network.h"
#include "network_scan.h"
#include "settings.h"
#include "sync.h"
#include "web_page_access.h"
#include "web_page_alone.h"
#include "web_page_json.h"
#include "web_page_pairing.h"
#include "web_page_restart.h"

#define MAX_NETWORKS 20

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
 * @brief Save if the user wants a server or not.
 *
 * The browser sends "use" with "server" or "alone". Without it, only the Wi-Fi changes.
 *
 * @return NULL if it worked, or a message for the user
 */
static const char* save_use(const cJSON* json)
{
    const char* use = web_page_json_get_text(json, "use");

    if (strcmp(use, "server") == 0)
    {
        return web_page_pairing_save(json);
    }

    if (strcmp(use, "alone") == 0)
    {
        return sync_forget_server() ? web_page_alone_save_name(json) : "The stick can't save this.";
    }

    return NULL;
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

    const char* problem = save_use(json);
    if (problem != NULL)
    {
        return problem;
    }

    if (!settings_save(SETTINGS_KEY_WIFI_NAME, name) ||
        !settings_save(SETTINGS_KEY_WIFI_PASSWORD, password))
    {
        return "The stick can't save this.";
    }

    return NULL;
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

    web_page_restart_soon();
    return web_page_json_send_ok(request);
}
