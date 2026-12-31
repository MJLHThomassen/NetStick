#include "sync_own_files.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include <esp_log.h>
#include <esp_timer.h>

#include "server_client.h"
#include "storage.h"
#include "sync_list.h"
#include "sync_own_files_writer.h"
#include "usb_drive.h"

#define US_PER_SECOND      1000000LL
#define WAIT_AFTER_ERROR_S 3600 // an older server doesn't know this request
#define WAIT_AFTER_LOST_S  300
#define NOTHING_SENT       0

static const char* TAG = "sync_own_files";

static bool s_is_requested = true;
static uint64_t s_sent_hash = NOTHING_SENT; // the hash of the list that the server has
static uint32_t s_sent_write_count;         // usb_drive_get_write_count() for that list
static int64_t s_retry_at_us;

/**
 * @brief Check if there can be a new list.
 */
static bool is_needed(void)
{
    bool has_changes = s_is_requested || usb_drive_get_write_count() != s_sent_write_count;
    return has_changes && esp_timer_get_time() >= s_retry_at_us;
}

static void wait_before_retry(int seconds)
{
    s_retry_at_us = esp_timer_get_time() + seconds * US_PER_SECOND;
}

/**
 * @brief Send the list, and remember the result.
 *
 * @return true if the server has the list now
 */
static bool send_list(sync_own_files_writer_t* writer)
{
    // The size and the hash come from the first time that the list was made.
    const uint64_t hash = writer->hash;
    const server_client_request_t request = {
        .path = "/api/device/own-files",
        .send = sync_own_files_writer_send,
        .send_size = writer->size,
        .send_type = SERVER_CLIENT_TYPE_LINES,
        .expected_status = SERVER_CLIENT_NO_CONTENT,
        .argument = writer,
    };
    int status = server_client_send(&request);

    if (status == SERVER_CLIENT_NO_CONTENT && writer->hash == hash)
    {
        ESP_LOGI(
            TAG, "sent a list of %d own files, %d more", writer->file_count, writer->left_out_count
        );
        s_sent_hash = hash;
        return true;
    }

    if (status != SERVER_CLIENT_NO_ANSWER)
    {
        wait_before_retry(WAIT_AFTER_ERROR_S);
    }
    else if (usb_drive_get_write_count() == writer->write_count)
    {
        wait_before_retry(WAIT_AFTER_LOST_S);
    }

    // If the machine wrote something, the list was stopped. Then try again after the next poll.
    return false;
}

/**
 * @brief Make the list, and send it if it is different from the last one.
 *
 * The list is made twice: first to get its size and hash, and then to send it. There is not enough
 * memory to keep a long list.
 *
 * @return true if the server has the list now
 */
static bool update_server(sync_own_files_writer_t* writer)
{
    if (!sync_list_read(&writer->synced, sync_path_hash_any_case) ||
        !sync_own_files_writer_measure(writer))
    {
        return false;
    }

    return writer->hash == s_sent_hash || send_list(writer);
}

void sync_own_files_request(void)
{
    s_is_requested = true;
}

void sync_own_files_reset(void)
{
    s_is_requested = true;
    s_sent_hash = NOTHING_SENT;
    s_retry_at_us = 0;
}

void sync_own_files_send(void)
{
    if (!is_needed())
    {
        return;
    }

    sync_own_files_writer_t* writer = calloc(1, sizeof(*writer));
    if (writer == NULL)
    {
        return;
    }

    writer->write_count = usb_drive_get_write_count();

    // The machine can keep reading the drive while the stick looks at the files.
    if (storage_borrow())
    {
        if (update_server(writer))
        {
            s_is_requested = false;
            s_sent_write_count = writer->write_count;
        }

        storage_return();
    }

    sync_list_free(&writer->synced);
    free(writer);
}
