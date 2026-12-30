#include "web_page_json.h"

#include <stdbool.h>
#include <string.h>

#define JSON_TYPE     "application/json"
#define TYPE_SIZE     40
#define MAX_BODY_SIZE 1025

/**
 * @brief Check if the request says that it has JSON.
 *
 * This is also for safety: browsers don't let other websites send this type to the stick.
 */
static bool has_json_type(httpd_req_t* request)
{
    char type[TYPE_SIZE] = "";
    httpd_req_get_hdr_value_str(request, "Content-Type", type, sizeof(type));
    return strncmp(type, JSON_TYPE, strlen(JSON_TYPE)) == 0;
}

/**
 * @brief Receive the whole body as text.
 */
static bool receive_body(httpd_req_t* request, char* body, size_t size)
{
    if (request->content_len >= size)
    {
        return false;
    }

    size_t received = 0;
    while (received < request->content_len)
    {
        int count = httpd_req_recv(request, &body[received], request->content_len - received);
        if (count <= 0)
        {
            return false;
        }
        received += (size_t)count;
    }

    body[received] = '\0';
    return true;
}

esp_err_t web_page_json_send(httpd_req_t* request, cJSON* json)
{
    char* text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);

    httpd_resp_set_type(request, JSON_TYPE);
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    esp_err_t result = httpd_resp_sendstr(request, text != NULL ? text : "{}");

    cJSON_free(text);
    return result;
}

esp_err_t web_page_json_send_ok(httpd_req_t* request)
{
    return web_page_json_send(request, cJSON_CreateObject());
}

esp_err_t web_page_json_send_error(httpd_req_t* request, const char* status, const char* message)
{
    httpd_resp_set_status(request, status);

    cJSON* json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "error", message);
    return web_page_json_send(request, json);
}

cJSON* web_page_json_receive(httpd_req_t* request)
{
    char body[MAX_BODY_SIZE];
    cJSON* json = NULL;

    if (has_json_type(request) && receive_body(request, body, sizeof(body)))
    {
        json = cJSON_Parse(body);
    }

    if (json == NULL)
    {
        web_page_json_send_error(
            request, WEB_PAGE_JSON_BAD_REQUEST, "The stick doesn't understand this request."
        );
    }

    return json;
}

const char* web_page_json_get_text(const cJSON* json, const char* key)
{
    const char* text = cJSON_GetStringValue(cJSON_GetObjectItem(json, key));
    return text != NULL ? text : "";
}
