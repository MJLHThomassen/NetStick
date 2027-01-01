#include "server_client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cJSON.h>
#include <esp_log.h>

#include "server_client_connection.h"

#define READ_BUFFER_SIZE  4096
#define ERROR_ANSWER_SIZE 256
#define ERROR_SIZE        160

static const char* TAG = "server_client";

static bool s_is_connected;
static char s_error[ERROR_SIZE];
static bool s_can_replace;

/**
 * @brief The start of an answer with an error.
 */
typedef struct error_answer_s
{
    char text[ERROR_ANSWER_SIZE];
    size_t length;
} error_answer_t;

static void set_error(const char* message)
{
    strlcpy(s_error, message, sizeof(s_error));
}

/**
 * @brief Send the request. Tries again with a new connection if the old one doesn't work.
 */
static bool send_with_retry(const server_client_request_t* request)
{
    // The server closes a connection that was not used for a while.
    bool can_be_closed = s_is_connected;

    if (server_client_connection_send(request))
    {
        return true;
    }

    bool is_stopped = request->should_stop != NULL && request->should_stop();
    if (!can_be_closed || is_stopped)
    {
        return false;
    }

    server_client_close();
    return server_client_connection_send(request);
}

/**
 * @brief Add a part of the answer. The rest is ignored if there is no room.
 */
static void add_error_text(error_answer_t* answer, const char* data, size_t size)
{
    size_t room = sizeof(answer->text) - 1 - answer->length;
    size_t part = size < room ? size : room;

    memcpy(&answer->text[answer->length], data, part);
    answer->length += part;
    answer->text[answer->length] = '\0';
}

/**
 * @brief Read the answer until it is complete.
 *
 * @param[in] request The request that was sent
 * @param[in] status The status code of the answer
 * @param[out] buffer Memory to work with, of READ_BUFFER_SIZE bytes
 * @param[out] error_answer Gets the text if the status is not the expected one
 *
 * @return true if the answer is complete
 */
static bool read_answer(
    const server_client_request_t* request, int status, char* buffer, error_answer_t* error_answer
)
{
    for (;;)
    {
        int size = server_client_connection_read(buffer, READ_BUFFER_SIZE);

        if (size < 0)
        {
            return false;
        }

        if (size == 0)
        {
            bool has_body =
                status != SERVER_CLIENT_NO_CONTENT && status != SERVER_CLIENT_NOT_CHANGED;
            return !has_body || server_client_connection_is_complete();
        }

        if (status != request->expected_status)
        {
            add_error_text(error_answer, buffer, (size_t)size);
        }
        else if (
            request->receive != NULL && !request->receive(request->argument, buffer, (size_t)size)
        )
        {
            return false;
        }
    }
}

/**
 * @brief Use the error message from the server if there is one, and see if a file can be replaced.
 */
static void set_error_from_answer(int status, const char* text)
{
    cJSON* json = cJSON_Parse(text);
    const cJSON* message = cJSON_GetObjectItem(json, "error");
    s_can_replace = cJSON_IsTrue(cJSON_GetObjectItem(json, "canReplace"));

    if (cJSON_IsString(message))
    {
        set_error(message->valuestring);
    }
    else if (status >= 300 && status < 400)
    {
        set_error(
            "The server sent the stick to another address. "
            "Check if it has to start with https://."
        );
    }
    else
    {
        snprintf(s_error, sizeof(s_error), "The server answered with error %d.", status);
    }

    cJSON_Delete(json);
}

void server_client_set_server(const char* address, const char* token, const char* certificate)
{
    server_client_close();
    server_client_connection_set_server(address, token, certificate);
}

void server_client_accept_any_certificate(void)
{
    server_client_close();
    server_client_connection_accept_any_certificate();
}

int server_client_send(const server_client_request_t* request)
{
    s_can_replace = false;

    if (!send_with_retry(request))
    {
        ESP_LOGW(TAG, "no answer from the server");
        set_error("The stick can't reach the server.");
        server_client_close();
        return SERVER_CLIENT_NO_ANSWER;
    }

    s_is_connected = true;
    int status = server_client_connection_get_status();

    error_answer_t error_answer = {0};
    char* buffer = malloc(READ_BUFFER_SIZE);
    bool ok = buffer != NULL && read_answer(request, status, buffer, &error_answer);
    free(buffer);

    if (!ok)
    {
        set_error("The connection to the server was lost.");
        server_client_close();
        return SERVER_CLIENT_NO_ANSWER;
    }

    if (status >= 300 && status != SERVER_CLIENT_NOT_CHANGED)
    {
        set_error_from_answer(status, error_answer.text);
    }

    return status;
}

const char* server_client_get_error(void)
{
    return s_error;
}

bool server_client_can_replace(void)
{
    return s_can_replace;
}

void server_client_close(void)
{
    server_client_connection_close();
    s_is_connected = false;
}
