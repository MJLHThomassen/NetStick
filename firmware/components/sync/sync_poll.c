#include "sync_poll.h"

#include <stdint.h>
#include <string.h>

#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <sdkconfig.h>

#include "server_client.h"
#include "storage.h"
#include "sync_about.h"
#include "sync_new_firmware_task.h"
#include "sync_error.h"
#include "sync_list.h"
#include "sync_manifest.h"
#include "sync_missing.h"
#include "sync_own_files.h"
#include "sync_report.h"
#include "sync_retry.h"
#include "sync_state.h"
#include "sync_update.h"
#include "usb_drive.h"

#define US_PER_SECOND      1000000LL
#define DEFAULT_INTERVAL_S 30
#define MIN_INTERVAL_S     5
#define MAX_INTERVAL_S     3600
#define IDLE_CHECK_MS      500
#define HEADER_LINE_SIZE   256

#define WAITING_MESSAGE                                                                            \
    "There are changes. The stick waits until the machine stops using the drive."

/**
 * @brief The first line of an answer.
 */
typedef struct first_line_s
{
    char text[HEADER_LINE_SIZE];
    size_t length;
    bool is_complete;
} first_line_t;

static int s_interval_s = DEFAULT_INTERVAL_S;
static bool s_is_waiting_reported; // the server knows that the stick waits for the machine

// ---- Ask the server

/**
 * @brief Keep the first line, and ignore the rest of the answer.
 */
static bool receive_first_line(void* argument, const char* data, size_t size)
{
    first_line_t* line = argument;

    for (size_t i = 0; i < size && !line->is_complete; i++)
    {
        if (data[i] == '\n')
        {
            line->is_complete = true;
        }
        else if (line->length < sizeof(line->text) - 1)
        {
            line->text[line->length] = data[i];
            line->length++;
        }
    }

    return true;
}

/**
 * @brief Ask if the files on the server are different from the files on the drive.
 *
 * @param[out] line Gets the first line of the manifest if there are changes
 *
 * @return The HTTP status code. SERVER_CLIENT_NOT_CHANGED if nothing changed.
 */
static int request_changes(first_line_t* line)
{
    server_client_request_t request = {
        .path = "/api/device/manifest",
        .expected_status = SERVER_CLIENT_OK,
        .receive = receive_first_line,
        .argument = line,
    };

    const char* etag = sync_list_get_version()->etag;
    if (etag[0] != '\0')
    {
        request.header_name = "If-None-Match";
        request.header_value = etag;
    }

    return server_client_send(&request);
}

static void set_interval(int seconds)
{
    if (seconds < MIN_INTERVAL_S)
    {
        seconds = MIN_INTERVAL_S;
    }

    if (seconds > MAX_INTERVAL_S)
    {
        seconds = MAX_INTERVAL_S;
    }

    s_interval_s = seconds;
}

// ---- Update the drive

/**
 * @brief Wait until the machine doesn't use the drive.
 *
 * @return false if the machine keeps using it. Then try again after the next poll.
 */
static bool wait_for_machine(void)
{
    const int64_t needed_idle_ms = CONFIG_NETSTICK_IDLE_SECONDS * 1000;
    const int64_t max_wait_s = s_interval_s + CONFIG_NETSTICK_IDLE_SECONDS;
    const int64_t give_up_at_us = esp_timer_get_time() + max_wait_s * US_PER_SECOND;

    while (usb_drive_get_idle_ms() < needed_idle_ms)
    {
        if (sync_get_state() != SYNC_STATE_WAITING)
        {
            sync_state_set(SYNC_STATE_WAITING, WAITING_MESSAGE);
        }

        if (esp_timer_get_time() > give_up_at_us)
        {
            return false;
        }

        vTaskDelay(pdMS_TO_TICKS(IDLE_CHECK_MS));
    }

    return true;
}

static void handle_failure(const char* revision, const char* message, bool needs_user)
{
    sync_retry_add_failure(revision, needs_user);
    sync_state_set(SYNC_STATE_FAILED, "%s", message);
    sync_report_send_problem(message);
}

/**
 * @brief Take the drive, update it, and give it back.
 */
static void update_drive(const char* revision)
{
    sync_state_set_download_count(0);
    sync_state_set_drive_full(false);
    sync_state_set(SYNC_STATE_UPDATING, "Updating");

    if (!storage_take())
    {
        handle_failure(revision, "The stick can't read its drive.", false);
        return;
    }

    sync_error_t error;
    sync_update_result_t result = sync_update_run(&error);
    sync_report_update_space();
    sync_missing_remember();
    storage_give(true);
    sync_own_files_request();

    if (result != SYNC_UPDATE_OK)
    {
        handle_failure(revision, error.message, result == SYNC_UPDATE_FILE_PROBLEM);
        return;
    }

    sync_retry_clear();
    sync_state_set_synced();
    sync_state_set(SYNC_STATE_OK, "Up to date");
    sync_report_request();
    sync_report_send_if_needed();
}

// ---- Handle the answer

/**
 * @brief Update the drive, if that is possible now.
 */
static void handle_changes(const char* revision)
{
    if (!sync_retry_is_allowed(revision))
    {
        return;
    }

    if (!storage_is_ok())
    {
        handle_failure(revision, "The stick can't read its SD card. Format it as FAT32.", false);
        return;
    }

    if (!wait_for_machine())
    {
        if (!s_is_waiting_reported)
        {
            s_is_waiting_reported = sync_report_send_problem(WAITING_MESSAGE);
        }
        return;
    }

    s_is_waiting_reported = false;
    update_drive(revision);
}

static void handle_no_changes(void)
{
    sync_state_set_synced();
    sync_report_send_if_needed();

    if (sync_get_state() != SYNC_STATE_OK)
    {
        sync_state_set(SYNC_STATE_OK, "Up to date");
    }
}

/**
 * @brief Handle that the stick was removed from the server.
 *
 * The stick keeps asking, because the user can undo this in the dashboard.
 */
static void handle_removed(void)
{
    if (sync_get_state() != SYNC_STATE_REMOVED)
    {
        sync_state_set(
            SYNC_STATE_REMOVED, "The server doesn't know this stick anymore. Pair it again."
        );
    }

    sync_retry_clear();
    sync_report_request();
    sync_own_files_reset();
    sync_about_reset();
    sync_new_firmware_reset();
}

static void handle_offline(const char* message)
{
    if (sync_get_state() != SYNC_STATE_OFFLINE)
    {
        sync_state_set(SYNC_STATE_OFFLINE, "%s", message);
    }
}

/**
 * @brief Make sure that the next update puts deleted files back.
 */
static void handle_missing_files(void)
{
    // Without a version, the server sends all files, also if nothing changed there.
    sync_list_clear_version();
    sync_retry_allow_now();
}

bool sync_poll_run(void)
{
    if (sync_missing_check())
    {
        handle_missing_files();
    }

    first_line_t line = {0};
    int status = request_changes(&line);

    switch (status)
    {
        case SERVER_CLIENT_NOT_CHANGED:
            handle_no_changes();
            return true;

        case SERVER_CLIENT_UNAUTHORIZED:
            handle_removed();
            return false;

        case SERVER_CLIENT_OK:
            break; // there are changes

        default:
            handle_offline(server_client_get_error());
            return false;
    }

    sync_manifest_header_t header;
    if (!sync_manifest_parse_header(line.text, &header))
    {
        handle_offline("The server sent something the stick doesn't understand.");
        return false;
    }

    set_interval(header.poll_seconds);
    handle_changes(header.revision);
    return true;
}

int sync_poll_get_interval_s(void)
{
    return s_interval_s;
}
