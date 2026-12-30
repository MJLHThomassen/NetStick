#include "sync_report.h"

#include <stddef.h>
#include <stdint.h>

#include <cJSON.h>
#include <esp_app_desc.h>

#include "server_client.h"
#include "storage_files.h"
#include "sync_list.h"

static uint64_t s_total_bytes;
static uint64_t s_free_bytes;
static bool s_is_needed;

/**
 * @brief Send a report.
 *
 * @param[in] problem A message for the user, or NULL if everything is up to date
 */
static bool send_report(const char* problem)
{
    cJSON* json = cJSON_CreateObject();

    if (problem != NULL)
    {
        cJSON_AddNullToObject(json, "revision");
        cJSON_AddStringToObject(json, "error", problem);
    }
    else
    {
        cJSON_AddStringToObject(json, "revision", sync_list_get_version()->revision);
        cJSON_AddNullToObject(json, "error");
    }

    cJSON_AddNumberToObject(json, "totalBytes", (double)s_total_bytes);
    cJSON_AddNumberToObject(json, "freeBytes", (double)s_free_bytes);
    cJSON_AddStringToObject(json, "firmware", esp_app_get_description()->version);

    char* text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (text == NULL)
    {
        return false;
    }

    const server_client_request_t request = {
        .path = "/api/device/status",
        .json = text,
        .expected_status = SERVER_CLIENT_NO_CONTENT,
    };
    int status = server_client_send(&request);
    cJSON_free(text);
    return status == SERVER_CLIENT_NO_CONTENT;
}

void sync_report_request(void)
{
    s_is_needed = true;
}

void sync_report_send_if_needed(void)
{
    if (s_is_needed && send_report(NULL))
    {
        s_is_needed = false;
    }
}

bool sync_report_send_problem(const char* message)
{
    return send_report(message);
}

void sync_report_update_space(void)
{
    storage_files_get_space(&s_total_bytes, &s_free_bytes);
}
