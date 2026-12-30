// HTTP and HTTPS requests to the server. Only used by the sync task.
#include "client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "settings.h"

static const char *TAG = "client";

#define TIMEOUT_MS 20000
#define READ_SIZE  4096

static esp_http_client_handle_t s_client;
static bool s_connected;
static char s_server[SERVER_MAX + 1];
static char s_token[TOKEN_MAX + 1];
static char s_etag[96];
static char s_error[160];

static esp_err_t on_event(esp_http_client_event_t *event)
{
    if (event->event_id == HTTP_EVENT_ON_HEADER && strcasecmp(event->header_key, "ETag") == 0) {
        strlcpy(s_etag, event->header_value, sizeof s_etag);
    }
    return ESP_OK;
}

void client_use(const char *server, const char *token)
{
    client_close();
    strlcpy(s_server, server, sizeof s_server);
    strlcpy(s_token, token, sizeof s_token);
}

void client_close(void)
{
    if (s_client) {
        esp_http_client_cleanup(s_client);
        s_client = NULL;
    }
    s_connected = false;
}

bool client_write(const char *data, size_t size)
{
    return esp_http_client_write(s_client, data, (int)size) == (int)size;
}

/**
 * Send the request and read the headers of the answer.
 * @return true if the server answered
 */
static bool start(const client_request_t *request)
{
    char url[SERVER_MAX + 128];
    snprintf(url, sizeof url, "%s%s", s_server, request->path);
    if (!s_client) {
        const esp_http_client_config_t config = {
            .url = url,
            .timeout_ms = TIMEOUT_MS,
            .event_handler = on_event,
            .crt_bundle_attach = esp_crt_bundle_attach,
            .buffer_size = 2048,
            .buffer_size_tx = 1024,
            .keep_alive_enable = true,
        };
        s_client = esp_http_client_init(&config);
        if (!s_client) {
            return false;
        }
    } else {
        esp_http_client_set_url(s_client, url);
    }

    char bearer[TOKEN_MAX + 8];
    snprintf(bearer, sizeof bearer, "Bearer %s", s_token);
    if (s_token[0]) {
        esp_http_client_set_header(s_client, "Authorization", bearer);
    }
    if (request->header) {
        esp_http_client_set_header(s_client, request->header, request->header_value);
    }
    const bool post = request->body || request->send;
    int length = request->body ? (int)strlen(request->body) : (int)request->send_size;
    esp_http_client_set_method(s_client, post ? HTTP_METHOD_POST : HTTP_METHOD_GET);
    if (post) {
        esp_http_client_set_header(s_client, "Content-Type", request->body ? "application/json" : "application/x-ndjson");
    } else {
        esp_http_client_delete_header(s_client, "Content-Type");
    }

    s_etag[0] = '\0';
    bool ok = esp_http_client_open(s_client, length) == ESP_OK &&
              (!request->body || client_write(request->body, (size_t)length)) && (!request->send || request->send(request->arg)) &&
              esp_http_client_fetch_headers(s_client) >= 0 && esp_http_client_get_status_code(s_client) > 0;
    if (request->header) {
        esp_http_client_delete_header(s_client, request->header);
    }
    return ok;
}

/** Use the error message from the server if there is one. */
static void read_error(int status, char *text)
{
    cJSON *json = cJSON_Parse(text);
    const cJSON *message = cJSON_GetObjectItem(json, "error");
    if (cJSON_IsString(message)) {
        strlcpy(s_error, message->valuestring, sizeof s_error);
    } else if (status >= 300 && status < 400) {
        strlcpy(s_error, "The server sent the stick to another address. Check if it has to start with https://.", sizeof s_error);
    } else {
        snprintf(s_error, sizeof s_error, "The server answered with error %d.", status);
    }
    cJSON_Delete(json);
}

int client_send(const client_request_t *request)
{
    // The server closes a connection that was not used for a while. Try again with a new one.
    bool reused = s_connected;
    bool ok = start(request);
    if (!ok && reused) {
        client_close();
        ok = start(request);
    }
    if (!ok) {
        ESP_LOGW(TAG, "no answer from %s", s_server);
        strlcpy(s_error, "The stick can't reach the server.", sizeof s_error);
        client_close();
        return -1;
    }
    s_connected = true;

    int status = esp_http_client_get_status_code(s_client);
    char *buffer = malloc(READ_SIZE);
    char text[256];
    size_t text_size = 0;
    ok = buffer != NULL;
    while (ok) {
        int size = esp_http_client_read(s_client, buffer, READ_SIZE);
        if (size <= 0) {
            ok = size == 0 && (status == 304 || status == 204 || esp_http_client_is_complete_data_received(s_client));
            break;
        }
        if (status == request->want) {
            ok = !request->receive || request->receive(request->arg, buffer, (size_t)size);
        } else {
            size_t part = sizeof text - 1 - text_size;
            part = (size_t)size < part ? (size_t)size : part;
            memcpy(text + text_size, buffer, part);
            text_size += part;
        }
    }
    free(buffer);
    if (!ok) {
        strlcpy(s_error, "The connection to the server was lost.", sizeof s_error);
        client_close();
        return -1;
    }
    if (status >= 300 && status != 304) {
        text[text_size] = '\0';
        read_error(status, text);
    }
    return status;
}

const char *client_etag(void)
{
    return s_etag;
}

const char *client_error(void)
{
    return s_error;
}
