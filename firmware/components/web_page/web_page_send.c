#include "web_page_send.h"

#include <stdbool.h>

#include "storage_path.h"
#include "sync_send.h"
#include "web_page_json.h"

/**
 * @brief Get the name of a state for the web page. page/sends.js uses the same names.
 */
static const char* get_state_name(sync_send_state_t state)
{
    switch (state)
    {
        case SYNC_SEND_STATE_NONE:
            return "none";
        case SYNC_SEND_STATE_WAITING:
            return "waiting";
        case SYNC_SEND_STATE_SENDING:
            return "sending";
        case SYNC_SEND_STATE_DONE:
            return "done";
        case SYNC_SEND_STATE_FAILED:
            return "failed";
    }

    return "";
}

void web_page_send_add_status(cJSON* json)
{
    sync_send_info_t info;
    sync_send_state_t state = sync_send_get(&info);

    cJSON* send = cJSON_AddObjectToObject(json, "send");
    cJSON_AddStringToObject(send, "state", get_state_name(state));
    cJSON_AddStringToObject(send, "path", info.path);
    cJSON_AddStringToObject(send, "message", info.message);
    cJSON_AddBoolToObject(send, "exists", info.exists);
    cJSON_AddNumberToObject(send, "sent", info.sent_bytes);
    cJSON_AddNumberToObject(send, "total", info.total_bytes);
}

esp_err_t web_page_send_handle_post(httpd_req_t* request)
{
    cJSON* json = web_page_json_receive(request);
    if (json == NULL)
    {
        return ESP_OK; // the error is already sent
    }

    const char* path = web_page_json_get_text(json, "path");
    bool can_replace = cJSON_IsTrue(cJSON_GetObjectItem(json, "replace"));
    bool is_safe = storage_path_is_safe(path);
    bool is_started = is_safe && sync_send_start(path, can_replace);
    cJSON_Delete(json);

    if (!is_safe)
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_BAD_REQUEST, "The stick can't use this name."
        );
    }

    if (!is_started)
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_BUSY, "The stick is still sending another file."
        );
    }

    return web_page_json_send_ok(request);
}
