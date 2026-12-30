#include "sync.h"

#include <stdbool.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "network.h"
#include "server_client.h"
#include "settings.h"
#include "storage.h"
#include "sync_conflicts.h"
#include "sync_own_files.h"
#include "sync_pairing.h"
#include "sync_poll.h"
#include "sync_recovery.h"
#include "sync_report.h"
#include "sync_retry.h"
#include "sync_state.h"

#define TASK_STACK_SIZE   (16 * 1024)
#define TASK_PRIORITY     4
#define WAIT_OFFLINE_S    1
#define WAIT_NOT_PAIRED_S 60

static TaskHandle_t s_task;

static bool is_paired(void)
{
    char token[SETTINGS_TOKEN_SIZE];
    return settings_read(SETTINGS_KEY_TOKEN, token, sizeof(token));
}

/**
 * @brief Do the next step: pair, or ask the server for changes.
 *
 * @return Seconds until the next step
 */
static int run_step(void)
{
    if (network_get_state() != NETWORK_STATE_ONLINE)
    {
        server_client_close();
        return WAIT_OFFLINE_S;
    }

    if (sync_pairing_is_requested())
    {
        return sync_pairing_run();
    }

    if (!is_paired())
    {
        if (sync_get_state() != SYNC_STATE_NOT_PAIRED)
        {
            sync_state_set(SYNC_STATE_NOT_PAIRED, "Enter the server address and a pairing code.");
        }
        return WAIT_NOT_PAIRED_S;
    }

    if (sync_poll_run())
    {
        sync_own_files_send();
    }

    return sync_poll_get_interval_s();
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

    if (storage_is_ok())
    {
        sync_recovery_run();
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

    if (s_task != NULL)
    {
        xTaskNotifyGive(s_task);
    }
}
