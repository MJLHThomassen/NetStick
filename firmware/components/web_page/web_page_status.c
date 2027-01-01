#include "web_page_status.h"

#include <cJSON.h>
#include <esp_app_desc.h>
#include <esp_timer.h>
#include <sdkconfig.h>

#include "drive.h"
#include "network.h"
#include "settings.h"
#include "storage.h"
#include "storage_files.h"
#include "sync.h"
#include "sync_own_change.h"
#include "usb_drive.h"
#include "web_page_access.h"
#include "web_page_firmware.h"
#include "web_page_json.h"
#include "web_page_pairing.h"
#include "web_page_screen.h"
#include "web_page_send.h"
#include "web_page_version.h"

#define US_PER_SECOND 1000000LL
#define IDLE_MS       (CONFIG_NETSTICK_IDLE_SECONDS * 1000)

/**
 * @brief Get the name of a state for the web page. page/cards.js uses the same names.
 */
static const char* get_state_name(sync_state_t state)
{
    switch (state)
    {
        case SYNC_STATE_ALONE:
            return "alone";
        case SYNC_STATE_NOT_PAIRED:
            return "not_paired";
        case SYNC_STATE_PAIRING:
        case SYNC_STATE_NO_ANSWER:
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
    cJSON_AddNumberToObject(json, "synced", sync_get_seconds_since_sync());

    // The same numbers as on the screen of the stick: only the files that it downloads.
    int done_count;
    int total_count;
    sync_get_download_progress(&done_count, &total_count);
    cJSON* progress = cJSON_AddObjectToObject(json, "progress");
    cJSON_AddNumberToObject(progress, "done", done_count);
    cJSON_AddNumberToObject(progress, "total", total_count);
}

/**
 * @brief Add the files that have the same name as a file of the user.
 */
static void add_conflicts(cJSON* json)
{
    cJSON* paths = cJSON_AddArrayToObject(json, "conflicts");
    char path[SYNC_OWN_CHANGE_PATH_SIZE];

    for (int i = 0; sync_get_conflict(i, path, sizeof(path)); i++)
    {
        cJSON_AddItemToArray(paths, cJSON_CreateString(path));
    }
}

/**
 * @brief Check if others can't read what the stick and the server send to each other.
 *
 * @param[in] server The address that the user sees
 */
static bool is_encrypted(const char* server)
{
    char address[SETTINGS_SERVER_SIZE];
    if (!settings_read(SETTINGS_KEY_SECURE_SERVER, address, sizeof(address)))
    {
        strlcpy(address, server, sizeof(address));
    }

    return strncmp(address, "https://", strlen("https://")) == 0;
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
    cJSON_AddBoolToObject(json, "encrypted", is_encrypted(server));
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
    cJSON_AddStringToObject(json, "setupName", network_get_setup_name());
    cJSON_AddStringToObject(json, "ip", ip);
    cJSON_AddNumberToObject(json, "rssi", network_get_signal_dbm());
}

static void add_drive(cJSON* json)
{
    cJSON_AddStringToObject(json, "storage", drive_get_name());
    cJSON_AddBoolToObject(json, "storageOk", storage_is_ok());
    cJSON_AddBoolToObject(json, "machine", usb_drive_is_connected());
    cJSON_AddBoolToObject(json, "driveInUse", usb_drive_get_idle_ms() < IDLE_MS);
    cJSON_AddBoolToObject(json, "driveAway", storage_is_ok() && storage_is_taken());
    cJSON_AddNumberToObject(json, "filesVersion", web_page_version_get_files());

    uint64_t total_bytes;
    uint64_t free_bytes;
    storage_files_get_known_space(&total_bytes, &free_bytes);
    cJSON* space = cJSON_AddObjectToObject(json, "space");
    cJSON_AddNumberToObject(space, "total", (double)total_bytes);
    cJSON_AddNumberToObject(space, "free", (double)free_bytes);
}

static void add_device(cJSON* json)
{
    cJSON_AddStringToObject(json, "board", CONFIG_NETSTICK_BOARD_NAME);
    cJSON_AddStringToObject(json, "firmware", esp_app_get_description()->version);
    cJSON_AddNumberToObject(json, "uptime", (double)(esp_timer_get_time() / US_PER_SECOND));
}

esp_err_t web_page_status_handle_get(httpd_req_t* request)
{
    cJSON* json = cJSON_CreateObject();
    add_sync(json);
    add_server(json);
    add_network(json);
    add_drive(json);
    add_device(json);
    web_page_screen_add_status(json);

    bool has_access = web_page_access_is_given(request);
    cJSON_AddBoolToObject(json, "access", has_access);
    if (has_access)
    {
        // The names of files are not for everyone.
        add_conflicts(json);
        web_page_send_add_status(json);
        web_page_firmware_add_status(json);
    }

    return web_page_json_send(request, json);
}
