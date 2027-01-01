#include "sync_disconnect.h"

#include <stdio.h>
#include <unistd.h>

#include <sdkconfig.h>

#include "firmware_update.h"
#include "server_client.h"
#include "settings.h"
#include "storage.h"
#include "sync.h"
#include "sync_about.h"
#include "sync_conflicts.h"
#include "sync_list.h"
#include "sync_own_files.h"
#include "sync_pairing.h"
#include "sync_path.h"
#include "sync_report.h"
#include "sync_retry.h"
#include "sync_state.h"
#include "usb_drive.h"

#define IDLE_MS      (CONFIG_NETSTICK_IDLE_SECONDS * 1000)
#define RETRY_WAIT_S 1

static volatile bool s_is_requested;

static bool has_setting(const char* key)
{
    char value[SETTINGS_SERVER_SIZE];
    return settings_read(key, value, sizeof(value));
}

bool sync_disconnect_is_alone(void)
{
    return !has_setting(SETTINGS_KEY_TOKEN) && !has_setting(SETTINGS_KEY_NEW_SERVER);
}

/**
 * @brief Remove the list of synced files. Without it, all files belong to the user.
 *
 * @return true if it is gone
 */
static bool remove_list(void)
{
    sync_list_clear_version();
    unlink(SYNC_PATH_NEW_LIST);
    unlink(SYNC_PATH_LIST);
    return access(SYNC_PATH_LIST, F_OK) != 0;
}

/**
 * @brief Tell the server. If it doesn't answer, it only sees that the stick is offline.
 */
static void tell_server(void)
{
    const server_client_request_t request = {
        .path = "/api/device/disconnect",
        .json = "{}",
        .expected_status = SERVER_CLIENT_NO_CONTENT,
    };
    server_client_send(&request);
    server_client_close();
}

static void forget_everything(void)
{
    sync_forget_server();
    sync_pairing_use_saved_server();

    // Forget an update that the server started. If it already runs, it still needs its check.
    char id[SETTINGS_FIRMWARE_TASK_SIZE];
    firmware_update_get_task(id);
    if (id[0] != '\0' && firmware_update_get_state() != FIRMWARE_UPDATE_CHECKING)
    {
        firmware_update_clear();
    }

    sync_report_request();
    sync_own_files_reset();
    sync_about_reset();
    sync_retry_clear();
    sync_conflicts_clear();
    sync_state_set_drive_full(false);
}

bool sync_disconnect_is_requested(void)
{
    return s_is_requested;
}

int sync_disconnect_run(bool is_online)
{
    if (storage_is_ok())
    {
        if (usb_drive_get_idle_ms() < IDLE_MS || !storage_take())
        {
            return RETRY_WAIT_S;
        }

        // If the power is cut after this, the stick is still paired. Then it makes a new list.
        bool ok = remove_list();
        storage_give(false); // the machine can't see the list, so it doesn't have to read again
        if (!ok)
        {
            return RETRY_WAIT_S;
        }
    }

    if (is_online && has_setting(SETTINGS_KEY_TOKEN))
    {
        tell_server();
    }

    forget_everything();
    s_is_requested = false;
    return 0;
}

void sync_disconnect_clean_up(void)
{
    // Before the Wi-Fi is set up, the stick doesn't know yet if the user has a server.
    if (sync_disconnect_is_alone() && has_setting(SETTINGS_KEY_WIFI_NAME))
    {
        remove_list();
    }
}

void sync_disconnect(void)
{
    s_is_requested = true;
    sync_run_now();
}

bool sync_forget_server(void)
{
    // The stick is not paired anymore when the token is gone, so that one is first.
    return settings_remove(SETTINGS_KEY_TOKEN) && settings_remove(SETTINGS_KEY_NEW_CODE) &&
           settings_remove(SETTINGS_KEY_NEW_CERTIFICATE) &&
           settings_remove(SETTINGS_KEY_NEW_SERVER) && settings_remove(SETTINGS_KEY_SERVER) &&
           settings_remove(SETTINGS_KEY_SECURE_SERVER) && settings_remove(SETTINGS_KEY_CERTIFICATE);
}
