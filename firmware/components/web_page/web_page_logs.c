#include "web_page_logs.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <cJSON.h>

#include "logs.h"

#define QUERY_SIZE 32
#define PART_SIZE  512

/**
 * @brief Get the name of a level for the web page. page/logs.js uses the same names.
 */
static const char* get_level_name(logs_level_t level)
{
    switch (level)
    {
        case LOGS_LEVEL_WARNING:
            return "warning";
        case LOGS_LEVEL_ERROR:
            return "error";
        default:
            return "info";
    }
}

/**
 * @brief Get the number after "after=" in the address.
 *
 * @return The number, or 0 to send all lines
 */
static uint32_t get_after(httpd_req_t* request)
{
    char query[QUERY_SIZE];
    char value[QUERY_SIZE];
    if (httpd_req_get_url_query_str(request, query, sizeof(query)) != ESP_OK ||
        httpd_query_key_value(query, "after", value, sizeof(value)) != ESP_OK)
    {
        return 0;
    }

    // The numbers start again after the stick was unplugged. Then the page asks for a number that
    // is too high.
    uint32_t after = strtoul(value, NULL, 10);
    return after <= logs_get_newest_id() ? after : 0;
}

char* web_page_logs_make_json(const logs_line_t* line)
{
    cJSON* json = cJSON_CreateObject();
    cJSON_AddNumberToObject(json, "id", line->id);
    cJSON_AddNumberToObject(json, line->has_clock ? "at" : "uptime", line->time);
    cJSON_AddStringToObject(json, "level", get_level_name(line->level));
    cJSON_AddStringToObject(json, "part", line->part);
    cJSON_AddStringToObject(json, "text", line->text);
    if (line->is_before)
    {
        cJSON_AddTrueToObject(json, "before");
    }

    char* text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    return text;
}

static bool send_line(httpd_req_t* request, const logs_line_t* line)
{
    char* text = web_page_logs_make_json(line);
    bool ok = text != NULL && httpd_resp_sendstr_chunk(request, text) == ESP_OK &&
              httpd_resp_sendstr_chunk(request, "\n") == ESP_OK;
    cJSON_free(text);
    return ok;
}

esp_err_t web_page_logs_handle_get(httpd_req_t* request)
{
    httpd_resp_set_type(request, "application/x-ndjson");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");

    uint32_t last = logs_get_newest_id(); // newer lines go with the next request
    logs_line_t line = {.id = get_after(request)};
    while (line.id < last && logs_get_next(line.id, &line))
    {
        if (!send_line(request, &line))
        {
            return ESP_FAIL; // closes the connection
        }
    }

    return httpd_resp_send_chunk(request, NULL, 0);
}

esp_err_t web_page_logs_handle_get_all(httpd_req_t* request)
{
    httpd_resp_set_type(request, "text/plain; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");

    char part[PART_SIZE];
    uint32_t position = 0;
    size_t size;
    while ((size = logs_all_read(&position, part, sizeof(part))) > 0)
    {
        if (httpd_resp_send_chunk(request, part, (ssize_t)size) != ESP_OK)
        {
            return ESP_FAIL; // closes the connection
        }
    }

    return httpd_resp_send_chunk(request, NULL, 0);
}
