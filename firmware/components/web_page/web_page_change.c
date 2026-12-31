#include "web_page_change.h"

#include <cJSON.h>

#include "sync.h"
#include "web_page_drive.h"
#include "web_page_json.h"

/**
 * @brief A function that makes one change, with the JSON from the browser.
 */
typedef sync_own_change_result_t (*change_t)(const cJSON* json);

static sync_own_change_result_t make_folder(const cJSON* json)
{
    return sync_own_change_make_folder(web_page_json_get_text(json, "path"));
}

static sync_own_change_result_t move(const cJSON* json)
{
    return sync_own_change_move(
        web_page_json_get_text(json, "from"), web_page_json_get_text(json, "to")
    );
}

static sync_own_change_result_t delete(const cJSON* json)
{
    return sync_own_change_remove(web_page_json_get_text(json, "path"));
}

/**
 * @brief Take the drive, make a change, and send the result.
 */
static esp_err_t handle_change(httpd_req_t* request, change_t change)
{
    cJSON* json = web_page_json_receive(request);
    if (json == NULL)
    {
        return ESP_OK; // the error is already sent
    }

    web_page_drive_result_t drive_result = web_page_drive_begin_change();
    if (drive_result != WEB_PAGE_DRIVE_OK)
    {
        cJSON_Delete(json);
        return web_page_drive_send_error(request, drive_result);
    }

    sync_own_change_result_t result = change(json);
    cJSON_Delete(json);

    // A change that failed can be done for a part, for example when a folder is deleted.
    bool changed = result == SYNC_OWN_CHANGE_OK || result == SYNC_OWN_CHANGE_FAILED;
    web_page_drive_end_change(changed);
    return web_page_change_send_result(request, result);
}

esp_err_t web_page_change_handle_folder(httpd_req_t* request)
{
    return handle_change(request, make_folder);
}

esp_err_t web_page_change_handle_move(httpd_req_t* request)
{
    return handle_change(request, move);
}

esp_err_t web_page_change_handle_delete(httpd_req_t* request)
{
    return handle_change(request, delete);
}

esp_err_t web_page_change_handle_take(httpd_req_t* request)
{
    web_page_drive_result_t result = web_page_drive_begin_change();
    if (result != WEB_PAGE_DRIVE_OK)
    {
        return web_page_drive_send_error(request, result);
    }

    web_page_drive_end_change(false);
    return web_page_json_send_ok(request);
}

esp_err_t web_page_change_handle_reconnect(httpd_req_t* request)
{
    web_page_drive_result_t result = web_page_drive_begin_change();
    if (result != WEB_PAGE_DRIVE_OK)
    {
        return web_page_drive_send_error(request, result);
    }

    // The machine only reads the drive again if it thinks that there are changes.
    web_page_drive_end_change(true);
    web_page_drive_give_back();
    return web_page_json_send_ok(request);
}

esp_err_t web_page_change_handle_sync(httpd_req_t* request)
{
    web_page_drive_give_back();
    sync_run_now();
    return web_page_json_send_ok(request);
}

esp_err_t web_page_change_send_result(httpd_req_t* request, sync_own_change_result_t result)
{
    switch (result)
    {
        case SYNC_OWN_CHANGE_OK:
            return web_page_json_send_ok(request);

        case SYNC_OWN_CHANGE_BAD_NAME:
            return web_page_json_send_error(
                request, WEB_PAGE_JSON_BAD_REQUEST, "The drive can't use this name."
            );

        case SYNC_OWN_CHANGE_NOT_FOUND:
            return web_page_json_send_error(
                request, WEB_PAGE_JSON_NOT_FOUND, "This is not on the stick anymore."
            );

        case SYNC_OWN_CHANGE_EXISTS:
            return web_page_json_send_error(
                request, WEB_PAGE_JSON_CONFLICT, "This name is already used on the stick."
            );

        case SYNC_OWN_CHANGE_FROM_SERVER:
            return web_page_json_send_error(
                request, WEB_PAGE_JSON_CONFLICT, "This comes from the server. Change it there."
            );

        case SYNC_OWN_CHANGE_FAILED:
            break;
    }

    return web_page_json_send_error(
        request, WEB_PAGE_JSON_FAILED, "The stick can't change its drive."
    );
}
