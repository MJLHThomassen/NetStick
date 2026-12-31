#include "sync_task_answer.h"

#include <stddef.h>
#include <stdio.h>

#include <cJSON.h>

#include "server_client.h"

void sync_task_answer_make_url(const char* id, char* url)
{
    snprintf(url, SYNC_TASK_ANSWER_URL_SIZE, "/api/device/tasks/%s", id);
}

int sync_task_answer_send(const char* id, const char* problem)
{
    cJSON* json = cJSON_CreateObject();
    if (problem != NULL)
    {
        cJSON_AddStringToObject(json, "error", problem);
    }
    char* text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (text == NULL)
    {
        return SERVER_CLIENT_NO_ANSWER;
    }

    char url[SYNC_TASK_ANSWER_URL_SIZE];
    sync_task_answer_make_url(id, url);
    const server_client_request_t request = {
        .path = url,
        .json = text,
        .expected_status = SERVER_CLIENT_NO_CONTENT,
    };
    int status = server_client_send(&request);
    cJSON_free(text);
    return status;
}
