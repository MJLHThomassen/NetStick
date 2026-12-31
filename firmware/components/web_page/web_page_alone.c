#include "web_page_alone.h"

#include <stddef.h>
#include <string.h>

#include "settings.h"
#include "sync.h"
#include "web_page_drive.h"
#include "web_page_json.h"

const char* web_page_alone_save_name(const cJSON* json)
{
    const char* name = web_page_json_get_text(json, "name");
    if (strlen(name) >= SETTINGS_STICK_NAME_SIZE)
    {
        return "This name is too long.";
    }

    return settings_save(SETTINGS_KEY_STICK_NAME, name) ? NULL : "The stick can't save this.";
}

esp_err_t web_page_alone_handle_name(httpd_req_t* request)
{
    cJSON* json = web_page_json_receive(request);
    if (json == NULL)
    {
        return ESP_OK; // the error is already sent
    }

    const char* problem = sync_get_state() == SYNC_STATE_ALONE
                              ? web_page_alone_save_name(json)
                              : "The name comes from the server. Change it there.";
    cJSON_Delete(json);
    if (problem != NULL)
    {
        return web_page_json_send_error(request, WEB_PAGE_JSON_BAD_REQUEST, problem);
    }

    return web_page_json_send_ok(request);
}

esp_err_t web_page_alone_handle_disconnect(httpd_req_t* request)
{
    // The stick has to change the drive for this. Tell the user now if the machine is using it.
    web_page_drive_result_t result = web_page_drive_begin_change();
    if (result == WEB_PAGE_DRIVE_USED_BY_MACHINE || result == WEB_PAGE_DRIVE_USED_BY_SYNC)
    {
        return web_page_drive_send_error(request, result);
    }

    if (result == WEB_PAGE_DRIVE_OK)
    {
        web_page_drive_end_change(false);
        web_page_drive_give_back();
    }

    sync_disconnect();
    return web_page_json_send_ok(request);
}
