#include "web_page_hostname.h"

#include <stddef.h>

#include <cJSON.h>

#include "network.h"
#include "web_page_json.h"
#include "web_page_restart.h"

esp_err_t web_page_hostname_handle_post(httpd_req_t* request)
{
    cJSON* json = web_page_json_receive(request);
    if (json == NULL)
    {
        return ESP_OK; // the error is already sent
    }

    const char* problem = network_set_hostname(web_page_json_get_text(json, "hostname"));
    cJSON_Delete(json);
    if (problem != NULL)
    {
        return web_page_json_send_error(request, WEB_PAGE_JSON_BAD_REQUEST, problem);
    }

    web_page_restart_soon();
    return web_page_json_send_ok(request);
}
