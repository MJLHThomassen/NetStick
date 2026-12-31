#include "github_client.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_log.h>

#define RELEASES_URL "https://github.com/MJLHThomassen/NetStick/releases/"

#define TIMEOUT_MS          20000
#define MAX_REDIRECTS       5
#define URL_SIZE            256
#define RANGE_SIZE          32
#define READ_BUFFER_SIZE    4096
#define RECEIVE_BUFFER_SIZE 2048
#define SEND_BUFFER_SIZE    2048 // GitHub sends the stick to a very long address

static const char* TAG = "github_client";

static esp_http_client_handle_t open_client(const github_client_request_t* request)
{
    char url[URL_SIZE];
    snprintf(url, sizeof(url), "%s%s", RELEASES_URL, request->path);

    const esp_http_client_config_t config = {
        .url = url,
        .timeout_ms = TIMEOUT_MS,
        .crt_bundle_attach = esp_crt_bundle_attach, // to check that this really is GitHub
        .buffer_size = RECEIVE_BUFFER_SIZE,
        .buffer_size_tx = SEND_BUFFER_SIZE,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);

    if (client != NULL && request->start > 0)
    {
        char range[RANGE_SIZE];
        snprintf(range, sizeof(range), "bytes=%" PRIu32 "-", request->start);
        esp_http_client_set_header(client, "Range", range);
    }

    return client;
}

static bool is_redirect(int status)
{
    return status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
}

/**
 * @brief Send the request. GitHub doesn't have the files itself, so follow it to another server.
 *
 * @return The HTTP status code, or GITHUB_CLIENT_NO_ANSWER
 */
static int send_request(esp_http_client_handle_t client)
{
    for (int i = 0; i <= MAX_REDIRECTS; i++)
    {
        if (esp_http_client_open(client, 0) != ESP_OK || esp_http_client_fetch_headers(client) < 0)
        {
            return GITHUB_CLIENT_NO_ANSWER;
        }

        int status = esp_http_client_get_status_code(client);
        if (!is_redirect(status))
        {
            return status > 0 ? status : GITHUB_CLIENT_NO_ANSWER;
        }

        // This refuses an address without https.
        if (esp_http_client_set_redirection(client) != ESP_OK)
        {
            return GITHUB_CLIENT_NO_ANSWER;
        }
        esp_http_client_close(client);
    }

    return GITHUB_CLIENT_NO_ANSWER;
}

/**
 * @brief Pass the file on, part by part.
 *
 * @return true if it is complete
 */
static bool read_file(esp_http_client_handle_t client, const github_client_request_t* request)
{
    char* buffer = malloc(READ_BUFFER_SIZE);
    if (buffer == NULL)
    {
        return false;
    }

    int size = 0;
    do
    {
        size = esp_http_client_read(client, buffer, READ_BUFFER_SIZE);
        if (size > 0 && !request->receive(request->argument, buffer, (size_t)size))
        {
            size = -1;
        }
    } while (size > 0);

    free(buffer);
    return size == 0 && esp_http_client_is_complete_data_received(client);
}

int github_client_download(const github_client_request_t* request)
{
    esp_http_client_handle_t client = open_client(request);
    if (client == NULL)
    {
        return GITHUB_CLIENT_NO_ANSWER;
    }

    int expected_status = request->start > 0 ? GITHUB_CLIENT_PARTIAL : GITHUB_CLIENT_OK;
    int status = send_request(client);

    if (status == expected_status && !read_file(client, request))
    {
        status = GITHUB_CLIENT_NO_ANSWER;
    }
    if (status != expected_status)
    {
        ESP_LOGW(TAG, "can't download %s: %d", request->path, status);
    }

    esp_http_client_cleanup(client);
    return status;
}
