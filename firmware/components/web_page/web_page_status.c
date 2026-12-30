#include "web_page_status.h"

#include <cJSON.h>
#include <esp_app_desc.h>
#include <sdkconfig.h>

#include "drive.h"
#include "network.h"
#include "settings.h"
#include "storage.h"
#include "sync.h"
#include "usb_drive.h"
#include "web_page_json.h"
#include "web_page_pairing.h"

/**
 * @brief Get the name of a state for the web page. index.html uses the same names.
 */
static const char* get_state_name(sync_state_t state)
{
    switch (state)
    {
        case SYNC_STATE_NOT_PAIRED:
            return "not_paired";
        case SYNC_STATE_PAIRING:
            return "pairing";
        case SYNC_STATE_REMOVED:
            return "removed";
        case SYNC_STATE_CONNECTING:
            return "connecting";
        case SYNC_STATE_OFFLINE:
            return "offline";
        case SYNC_STATE_WAITING:
            return "waiting";
        case SYNC_STATE_UPDATING:
            return "updating";
        case SYNC_STATE_FAILED:
            return "failed";
        case SYNC_STATE_OK:
            return "ok";
    }

    return "";
}

static void add_sync(cJSON* json)
{
    char message[SYNC_MESSAGE_SIZE];
    sync_state_t state = sync_get_message(message, sizeof(message));

    cJSON_AddStringToObject(json, "state", get_state_name(state));
    cJSON_AddStringToObject(json, "message", message);
}

static void add_server(cJSON* json)
{
    char stick_name[SETTINGS_STICK_NAME_SIZE];
    settings_read(SETTINGS_KEY_STICK_NAME, stick_name, sizeof(stick_name));

    // If the stick is not paired yet, show the address that the user entered.
    char server[SETTINGS_SERVER_SIZE];
    if (!settings_read(SETTINGS_KEY_SERVER, server, sizeof(server)))
    {
        settings_read(SETTINGS_KEY_NEW_SERVER, server, sizeof(server));
    }

    cJSON_AddStringToObject(json, "name", stick_name);
    cJSON_AddStringToObject(json, "server", server);
    cJSON_AddBoolToObject(json, "mayPair", web_page_pairing_is_allowed());
}

static void add_network(cJSON* json)
{
    char wifi_name[SETTINGS_WIFI_NAME_SIZE];
    settings_read(SETTINGS_KEY_WIFI_NAME, wifi_name, sizeof(wifi_name));

    char ip[NETWORK_IP_SIZE];
    network_get_ip(ip, sizeof(ip));

    const char* error = network_get_error();

    cJSON_AddBoolToObject(json, "setup", network_get_state() == NETWORK_STATE_SETUP);
    cJSON_AddStringToObject(json, "ssid", wifi_name);
    cJSON_AddStringToObject(json, "wifiError", error != NULL ? error : "");
    cJSON_AddStringToObject(json, "hostname", network_get_hostname());
    cJSON_AddStringToObject(json, "ip", ip);
}

static void add_drive(cJSON* json)
{
    cJSON_AddStringToObject(json, "storage", drive_get_name());
    cJSON_AddBoolToObject(json, "storageOk", storage_is_ok());
    cJSON_AddBoolToObject(json, "machine", usb_drive_is_connected());
}

static void add_device(cJSON* json)
{
    cJSON_AddStringToObject(json, "board", CONFIG_NETSTICK_BOARD_NAME);
    cJSON_AddStringToObject(json, "firmware", esp_app_get_description()->version);
}

esp_err_t web_page_status_handle_get(httpd_req_t* request)
{
    cJSON* json = cJSON_CreateObject();
    add_sync(json);
    add_server(json);
    add_network(json);
    add_drive(json);
    add_device(json);
    return web_page_json_send(request, json);
}
