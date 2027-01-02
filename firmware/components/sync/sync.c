#include "sync.h"

#include <stdbool.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "firmware_update.h"
#include "network.h"
#include "server_client.h"
#include "settings.h"
#include "storage.h"
#include "sync_about.h"
#include "sync_clock.h"
#include "sync_conflicts.h"
#include "sync_disconnect.h"
#include "sync_firmware.h"
#include "sync_new_firmware_task.h"
#include "sync_own_files.h"
#include "sync_pairing.h"
#include "sync_poll.h"
#include "sync_recovery.h"
#include "sync_report.h"
#include "sync_retry.h"
#include "sync_send_task.h"
#include "sync_state.h"
#include "sync_tasks.h"

#define TASK_STACK_SIZE   (16 * 1024)
#define TASK_PRIORITY     4
#define WAIT_OFFLINE_S    1
#define WAIT_NOT_PAIRED_S 60
#define WAIT_SHORT_S      1

static TaskHandle_t s_task;

/**
 * @brief Show that the stick is used without a server.
 */
static void set_alone(void)
{
    if (sync_get_state() != SYNC_STATE_ALONE)
    {
        sync_state_set(SYNC_STATE_ALONE, "No server connected");
    }
}

static bool is_paired(void)
{
    char token[SETTINGS_TOKEN_SIZE];
    return settings_read(SETTINGS_KEY_TOKEN, token, sizeof(token));
}

/**
 * @brief Check if sync_run_now() was called, or if the Wi-Fi is gone.
 */
static bool should_stop_waiting(void)
{
    // Clearing 0 bits only reads the value. The sync task clears it when it waits.
    return ulTaskNotifyValueClear(NULL, 0) > 0 || network_get_state() != NETWORK_STATE_ONLINE;
}

/**
 * @brief Do the next step of an update, and look for new firmware on GitHub.
 */
static void update_firmware(bool has_server)
{
    sync_firmware_run(has_server);
    sync_new_firmware_run();
}

/**
 * @brief Do everything with the server once, and wait there for something new.
 *
 * @return Seconds until the next step
 */
static int sync_with_server(void)
{
    if (!sync_poll_run())
    {
        sync_send_give_up("The stick can't reach the server.");
        update_firmware(false);
        return sync_poll_get_interval_s();
    }

    sync_own_files_send();
    sync_about_send();
    if (firmware_update_confirm()) // the server answered, so the new firmware works
    {
        settings_protect(); // old firmware can't read the passwords after this
    }
    update_firmware(true);

    if (sync_send_run())
    {
        return 0; // sync now, because the file is new on the server
    }

    if (sync_send_is_waiting())
    {
        return WAIT_SHORT_S;
    }

    bool has_news = sync_tasks_run(sync_poll_get_interval_s(), should_stop_waiting);
    return has_news ? WAIT_SHORT_S : sync_poll_get_interval_s();
}

static void set_not_paired(void)
{
    if (sync_get_state() != SYNC_STATE_NOT_PAIRED)
    {
        sync_state_set(SYNC_STATE_NOT_PAIRED, "Enter the server address and a pairing code.");
    }
}

/**
 * @brief Show if the stick has a server, before it is online.
 */
static void set_first_state(void)
{
    if (sync_disconnect_is_alone())
    {
        set_alone();
    }
    else if (!is_paired() && !sync_pairing_is_requested())
    {
        set_not_paired();
    }
}

/**
 * @brief Do what a stick without a server needs.
 *
 * @return Seconds until the next step
 */
static int run_alone(void)
{
    set_alone();
    sync_clock_start();
    sync_send_give_up("Connect the stick to a server first.");
    if (firmware_update_confirm()) // the drive and the Wi-Fi work, so the new firmware is fine
    {
        settings_protect(); // old firmware can't read the passwords after this
    }
    update_firmware(false);

    // New firmware starts when the machine is quiet, so look at that more often.
    bool is_ready = firmware_update_get_state() == FIRMWARE_UPDATE_READY;
    return is_ready ? WAIT_SHORT_S : WAIT_NOT_PAIRED_S;
}

/**
 * @brief Do the next step: pair, or ask the server for changes.
 *
 * @return Seconds until the next step
 */
static int run_step(void)
{
    bool is_online = network_get_state() == NETWORK_STATE_ONLINE;

    if (sync_disconnect_is_requested())
    {
        return sync_disconnect_run(is_online);
    }

    if (!is_online)
    {
        server_client_close();
        sync_send_give_up("The stick has no Wi-Fi.");
        return WAIT_OFFLINE_S;
    }

    if (sync_disconnect_is_alone())
    {
        return run_alone();
    }

    sync_clock_stop();
    if (sync_pairing_is_requested())
    {
        return sync_pairing_run();
    }

    if (!is_paired())
    {
        sync_send_give_up("Pair the stick with a server first.");
        set_not_paired();
        return WAIT_NOT_PAIRED_S;
    }

    return sync_with_server();
}

static void sync_task(void* argument)
{
    sync_pairing_use_saved_server();

    for (;;)
    {
        int seconds = run_step();

        if (seconds > 0)
        {
            // Wait, or continue earlier when sync_run_now() is called.
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(seconds * 1000));
        }
    }
}

void sync_prepare(void)
{
    sync_state_start();
    sync_conflicts_start();
    sync_send_prepare();
    sync_new_firmware_prepare();
    set_first_state();

    if (storage_is_ok())
    {
        sync_recovery_run();
        sync_disconnect_clean_up();
        sync_report_update_space();
        sync_report_request();
    }
}

void sync_start(void)
{
    xTaskCreate(sync_task, "sync", TASK_STACK_SIZE, NULL, TASK_PRIORITY, &s_task);
}

void sync_run_now(void)
{
    sync_retry_allow_now();
    sync_wake();
}

void sync_wake(void)
{
    if (s_task != NULL)
    {
        xTaskNotifyGive(s_task);
    }
}
