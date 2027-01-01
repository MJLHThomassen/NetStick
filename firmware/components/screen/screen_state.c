#include "screen_state.h"

#include <string.h>

#include "firmware_update.h"
#include "firmware_update_image.h"
#include "storage.h"
#include "storage_files.h"
#include "sync_new_firmware.h"
#include "usb_drive.h"

/**
 * @brief Read the address of the server, without "http://" and without a "/" at the end.
 */
static void read_server(char server[SETTINGS_SERVER_SIZE])
{
    char address[SETTINGS_SERVER_SIZE];

    // While the stick is pairing, show the address that the user entered.
    if (!settings_read(SETTINGS_KEY_NEW_SERVER, address, sizeof(address)) ||
        sync_get_state() != SYNC_STATE_NO_ANSWER)
    {
        settings_read(SETTINGS_KEY_SERVER, address, sizeof(address));
    }

    const char* name = strstr(address, "://");
    strlcpy(server, name != NULL ? name + strlen("://") : address, SETTINGS_SERVER_SIZE);

    size_t length = strlen(server);
    if (length > 0 && server[length - 1] == '/')
    {
        server[length - 1] = '\0';
    }
}

static void read_network(screen_state_t* state)
{
    state->network = network_get_state();
    state->network_problem = network_get_problem();
    state->has_wifi =
        settings_read(SETTINGS_KEY_WIFI_NAME, state->wifi_name, sizeof(state->wifi_name));
    state->signal_dbm = network_get_signal_dbm();
    network_get_ip(state->ip, sizeof(state->ip));
    strlcpy(state->hostname, network_get_hostname(), sizeof(state->hostname));
    strlcpy(state->setup_name, network_get_setup_name(), sizeof(state->setup_name));
    state->has_phone = network_has_phone();

    if (state->network == NETWORK_STATE_ONLINE)
    {
        state->was_online = true;
    }
}

static void read_sync(screen_state_t* state)
{
    state->sync = sync_get_state();
    state->seconds_since_sync = sync_get_seconds_since_sync();
    state->is_drive_full = sync_is_drive_full();
    sync_get_download_progress(&state->downloaded_count, &state->download_count);
    settings_read(SETTINGS_KEY_STICK_NAME, state->stick_name, sizeof(state->stick_name));
    read_server(state->server);

    if (!sync_get_conflict(0, state->conflict, sizeof(state->conflict)))
    {
        state->conflict[0] = '\0';
    }
}

static void read_firmware(screen_state_t* state)
{
    firmware_update_state_t update = firmware_update_get_state();
    state->is_firmware_busy = firmware_update_is_busy();
    state->is_firmware_loading = update == FIRMWARE_UPDATE_LOADING;
    state->is_firmware_waiting = update == FIRMWARE_UPDATE_READY;
    state->firmware_percent = firmware_update_image_get_percent();
    firmware_update_get_version(state->firmware_version);

    sync_new_firmware_t new_firmware;
    sync_new_firmware_get(&new_firmware);
    state->is_firmware_available =
        update == FIRMWARE_UPDATE_NONE && new_firmware.version[0] != '\0';
    if (state->is_firmware_available)
    {
        strlcpy(state->firmware_version, new_firmware.version, sizeof(state->firmware_version));
    }
}

void screen_state_read(screen_state_t* state)
{
    state->is_machine_connected = usb_drive_is_connected();
    state->is_drive_ok = storage_is_ok();
    state->is_drive_taken = storage_is_taken();
    storage_files_get_known_space(&state->total_bytes, &state->free_bytes);
    screen_files_get(&state->files);
    read_firmware(state);
    read_network(state);
    read_sync(state);
}

bool screen_state_has_problem(const screen_state_t* state)
{
    return state->sync == SYNC_STATE_WAITING || state->sync == SYNC_STATE_FAILED ||
           state->is_firmware_waiting;
}
