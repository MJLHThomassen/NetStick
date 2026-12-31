#include "web_page_firmware.h"

#include <stdbool.h>
#include <stdlib.h>

#include "firmware_update.h"
#include "firmware_update_image.h"
#include "sync_new_firmware.h"
#include "web_page_json.h"

/**
 * @brief Get the name of the state for the web page. page/firmware.js uses the same names.
 */
static const char* get_state_name(const sync_new_firmware_t* new_firmware)
{
    if (firmware_update_is_busy())
    {
        return "installing";
    }

    switch (firmware_update_get_state())
    {
        case FIRMWARE_UPDATE_LOADING:
            return "copying";
        case FIRMWARE_UPDATE_READY:
            return "waiting";
        default:
            break;
    }

    if (new_firmware->is_starting)
    {
        return "starting";
    }
    return new_firmware->version[0] != '\0' ? "available" : "none";
}

void web_page_firmware_add_status(cJSON* json)
{
    sync_new_firmware_t new_firmware;
    sync_new_firmware_get(&new_firmware);

    // The dashboard can start an update too, so the stick may not know this version yet.
    char version[SETTINGS_FIRMWARE_VERSION_SIZE];
    firmware_update_get_version(version);
    bool is_updating = version[0] != '\0';

    cJSON* update = cJSON_AddObjectToObject(json, "update");
    cJSON_AddStringToObject(update, "state", get_state_name(&new_firmware));
    cJSON_AddStringToObject(update, "version", is_updating ? version : new_firmware.version);
    cJSON_AddNumberToObject(update, "part", firmware_update_image_get_percent() / 100.0);
    cJSON_AddStringToObject(update, "message", new_firmware.error);
}

esp_err_t web_page_firmware_handle_get(httpd_req_t* request)
{
    char* answer = sync_new_firmware_copy_answer();
    if (answer == NULL)
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_NOT_FOUND, "There is no new firmware."
        );
    }

    httpd_resp_set_type(request, "application/json");
    esp_err_t result = httpd_resp_sendstr(request, answer);
    free(answer);
    return result;
}

esp_err_t web_page_firmware_handle_check(httpd_req_t* request)
{
    sync_new_firmware_check();
    return web_page_json_send_ok(request);
}

esp_err_t web_page_firmware_handle_update(httpd_req_t* request)
{
    cJSON* json = web_page_json_receive(request);
    if (json == NULL)
    {
        return ESP_OK; // the error is already sent
    }

    bool is_started = sync_new_firmware_install(web_page_json_get_text(json, "version"));
    cJSON_Delete(json);

    if (!is_started)
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_CONFLICT, "There is another version now. Try again."
        );
    }

    return web_page_json_send_ok(request);
}
