#include "web_page_drive.h"

#include <esp_timer.h>
#include <sdkconfig.h>

#include "storage.h"
#include "storage_files.h"
#include "sync_own_change.h"
#include "usb_drive.h"
#include "web_page_json.h"

#define KEEP_US (3 * 1000000LL) // how long the stick keeps the drive after a change
#define IDLE_MS (CONFIG_NETSTICK_IDLE_SECONDS * 1000)

static httpd_handle_t s_server;
static esp_timer_handle_t s_timer;

static bool s_is_taken;    // the web page has the drive, and can change files
static bool s_is_borrowed; // the web page only reads files
static bool s_has_changes;

static void give_back_work(void* argument)
{
    // A new request can have stopped the wait in the meantime, and started it again.
    if (!esp_timer_is_active(s_timer))
    {
        web_page_drive_give_back();
    }
}

/**
 * @brief Give the drive back in the task of the web server, because that task took it.
 */
static void handle_timer(void* argument)
{
    if (httpd_queue_work(s_server, give_back_work, NULL) != ESP_OK)
    {
        esp_timer_start_once(s_timer, KEEP_US); // try again later
    }
}

void web_page_drive_start(httpd_handle_t server)
{
    s_server = server;

    const esp_timer_create_args_t config = {
        .callback = handle_timer,
        .name = "web_drive",
    };
    ESP_ERROR_CHECK(esp_timer_create(&config, &s_timer));
}

web_page_drive_result_t web_page_drive_begin_read(void)
{
    if (s_is_taken)
    {
        return WEB_PAGE_DRIVE_OK;
    }

    if (!storage_is_ok())
    {
        return WEB_PAGE_DRIVE_FAILED;
    }

    if (storage_is_busy())
    {
        return WEB_PAGE_DRIVE_USED_BY_SYNC;
    }

    if (!storage_borrow())
    {
        return WEB_PAGE_DRIVE_USED_BY_MACHINE; // it wrote something a short time ago
    }

    s_is_borrowed = true;
    return WEB_PAGE_DRIVE_OK;
}

void web_page_drive_end_read(void)
{
    if (s_is_borrowed)
    {
        s_is_borrowed = false;
        storage_return();
    }
}

web_page_drive_result_t web_page_drive_begin_change(void)
{
    if (s_is_taken)
    {
        esp_timer_stop(s_timer);
        return WEB_PAGE_DRIVE_OK;
    }

    if (!storage_is_ok())
    {
        return WEB_PAGE_DRIVE_FAILED;
    }

    if (storage_is_busy())
    {
        return WEB_PAGE_DRIVE_USED_BY_SYNC;
    }

    if (usb_drive_get_idle_ms() < IDLE_MS)
    {
        return WEB_PAGE_DRIVE_USED_BY_MACHINE;
    }

    if (!storage_take())
    {
        return WEB_PAGE_DRIVE_FAILED;
    }

    s_is_taken = true;
    s_has_changes = false;
    return WEB_PAGE_DRIVE_OK;
}

void web_page_drive_end_change(bool changed)
{
    s_has_changes = s_has_changes || changed;
    ESP_ERROR_CHECK(esp_timer_start_once(s_timer, KEEP_US));
}

void web_page_drive_give_back(void)
{
    if (!s_is_taken)
    {
        return;
    }

    esp_timer_stop(s_timer);

    if (s_has_changes)
    {
        uint64_t total_bytes;
        uint64_t free_bytes;
        storage_files_get_space(&total_bytes, &free_bytes); // it remembers this for the status
    }

    s_is_taken = false;
    storage_give(s_has_changes);

    if (s_has_changes)
    {
        sync_own_change_report();
    }
}

esp_err_t web_page_drive_send_error(httpd_req_t* request, web_page_drive_result_t result)
{
    switch (result)
    {
        case WEB_PAGE_DRIVE_USED_BY_MACHINE:
            return web_page_json_send_error(
                request, WEB_PAGE_JSON_LOCKED, "The machine is using the drive."
            );

        case WEB_PAGE_DRIVE_USED_BY_SYNC:
            return web_page_json_send_error(
                request, WEB_PAGE_JSON_BUSY, "The stick is syncing with the server."
            );

        default:
            return web_page_json_send_error(
                request, WEB_PAGE_JSON_FAILED, "The stick can't read its drive."
            );
    }
}
