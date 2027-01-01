#include "server_client_connection.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <mbedtls/ssl.h>

#include "server_client_clock.h"
#include "settings.h"

#define TIMEOUT_MS          20000
#define RECEIVE_BUFFER_SIZE 2048
#define WAIT_STEP_MS        250
#define SEND_BUFFER_SIZE    1536 // the address has to fit
#define PATH_SIZE           1024 // it can have the path of a file
#define ETAG_SIZE           96

// The name in a certificate that a server made itself. It doesn't know its own address.
#define CERTIFICATE_NAME "NetStick"

static esp_http_client_handle_t s_client; // NULL if there is no connection
static char s_address[SETTINGS_SERVER_SIZE];
static char s_token[SETTINGS_TOKEN_SIZE];
static char s_certificate[SETTINGS_CERTIFICATE_SIZE]; // empty for a known provider
static bool s_accepts_any_certificate;
static char s_etag[ETAG_SIZE];
static char s_location[SETTINGS_SERVER_SIZE]; // where the server sent the stick

/**
 * @brief Use three headers of the answer. ESP-IDF calls this for every header.
 */
static esp_err_t handle_event(esp_http_client_event_t* event)
{
    if (event->event_id != HTTP_EVENT_ON_HEADER)
    {
        return ESP_OK;
    }

    if (strcasecmp(event->header_key, "ETag") == 0)
    {
        strlcpy(s_etag, event->header_value, sizeof(s_etag));
    }

    if (strcasecmp(event->header_key, "Location") == 0)
    {
        strlcpy(s_location, event->header_value, sizeof(s_location));
    }

    if (strcasecmp(event->header_key, "Date") == 0)
    {
        server_client_clock_set(event->header_value);
    }

    return ESP_OK;
}

/**
 * @brief Turn off the check of the certificate. ESP-IDF calls this before it connects.
 */
static esp_err_t skip_certificate_check(void* config)
{
    mbedtls_ssl_conf_authmode(config, MBEDTLS_SSL_VERIFY_NONE);
    return ESP_OK;
}

/**
 * @brief Set the address of the next request. Uses the same connection if there is one.
 */
static bool set_url(const char* path)
{
    char url[SETTINGS_SERVER_SIZE + PATH_SIZE];
    snprintf(url, sizeof(url), "%s%s", s_address, path);

    if (s_client != NULL)
    {
        return esp_http_client_set_url(s_client, url) == ESP_OK;
    }

    esp_http_client_config_t config = {
        .url = url,
        .timeout_ms = TIMEOUT_MS,
        .event_handler = handle_event,
        .buffer_size = RECEIVE_BUFFER_SIZE,
        .buffer_size_tx = SEND_BUFFER_SIZE,
        .keep_alive_enable = true,
    };

    if (s_accepts_any_certificate)
    {
        config.crt_bundle_attach = skip_certificate_check;
    }
    else if (s_certificate[0] != '\0')
    {
        config.cert_pem = s_certificate;
        config.common_name = CERTIFICATE_NAME;
    }
    else
    {
        config.crt_bundle_attach = esp_crt_bundle_attach;
    }

    s_client = esp_http_client_init(&config);
    return s_client != NULL;
}

static void set_headers(const server_client_request_t* request)
{
    if (s_token[0] != '\0')
    {
        char bearer[sizeof("Bearer ") + SETTINGS_TOKEN_SIZE];
        snprintf(bearer, sizeof(bearer), "Bearer %s", s_token);
        esp_http_client_set_header(s_client, "Authorization", bearer);
    }

    if (request->header_name != NULL)
    {
        esp_http_client_set_header(s_client, request->header_name, request->header_value);
    }
}

/**
 * @brief Choose GET or POST, and tell the server what kind of data comes.
 *
 * @return The size of the body
 */
static int set_method(const server_client_request_t* request)
{
    if (request->json != NULL)
    {
        esp_http_client_set_method(s_client, HTTP_METHOD_POST);
        esp_http_client_set_header(s_client, "Content-Type", "application/json");
        return (int)strlen(request->json);
    }

    if (request->send != NULL)
    {
        esp_http_client_set_method(s_client, HTTP_METHOD_POST);
        esp_http_client_set_header(s_client, "Content-Type", request->send_type);
        return (int)request->send_size;
    }

    esp_http_client_set_method(s_client, HTTP_METHOD_GET);
    esp_http_client_delete_header(s_client, "Content-Type");
    return 0;
}

static bool send_body(const server_client_request_t* request)
{
    if (request->json != NULL)
    {
        return server_client_write(request->json, strlen(request->json));
    }

    if (request->send != NULL)
    {
        return request->send(request->argument);
    }

    return true;
}

static bool should_stop(const server_client_request_t* request)
{
    return request->should_stop != NULL && request->should_stop();
}

/**
 * @brief Wait until the answer starts, in small steps. Stops if the request should stop.
 */
static bool wait_in_steps(const server_client_request_t* request)
{
    const int64_t max_ms = request->wait_seconds * 1000 + TIMEOUT_MS;
    const int64_t give_up_at_us = esp_timer_get_time() + max_ms * 1000;
    int64_t result = -ESP_ERR_HTTP_EAGAIN; // there is no answer yet

    esp_http_client_set_timeout_ms(s_client, WAIT_STEP_MS);
    while (result == -ESP_ERR_HTTP_EAGAIN && esp_timer_get_time() < give_up_at_us &&
           !should_stop(request))
    {
        result = esp_http_client_fetch_headers(s_client);
    }
    esp_http_client_set_timeout_ms(s_client, TIMEOUT_MS);

    return result >= 0;
}

static bool wait_for_answer(const server_client_request_t* request)
{
    bool has_answer = request->wait_seconds > 0 ? wait_in_steps(request)
                                                : esp_http_client_fetch_headers(s_client) >= 0;
    return has_answer && server_client_connection_get_status() > 0;
}

void server_client_connection_set_server(
    const char* address, const char* token, const char* certificate
)
{
    // Waiting in steps gives a warning for every step.
    esp_log_level_set("HTTP_CLIENT", ESP_LOG_ERROR);

    server_client_connection_close();
    strlcpy(s_address, address, sizeof(s_address));
    strlcpy(s_token, token, sizeof(s_token));
    strlcpy(s_certificate, certificate, sizeof(s_certificate));
    s_accepts_any_certificate = false;
}

void server_client_connection_accept_any_certificate(void)
{
    server_client_connection_close();
    s_token[0] = '\0';
    s_accepts_any_certificate = true;
}

bool server_client_connection_send(const server_client_request_t* request)
{
    if (!set_url(request->path))
    {
        return false;
    }

    set_headers(request);
    int body_size = set_method(request);
    s_etag[0] = '\0';
    s_location[0] = '\0';

    bool ok = esp_http_client_open(s_client, body_size) == ESP_OK && send_body(request) &&
              wait_for_answer(request);

    // The next request uses the same connection, and must not get this header.
    if (request->header_name != NULL)
    {
        esp_http_client_delete_header(s_client, request->header_name);
    }

    return ok;
}

int server_client_connection_read(char* data, size_t size)
{
    return esp_http_client_read(s_client, data, (int)size);
}

int server_client_connection_get_status(void)
{
    return esp_http_client_get_status_code(s_client);
}

bool server_client_connection_is_complete(void)
{
    return esp_http_client_is_complete_data_received(s_client);
}

void server_client_connection_close(void)
{
    if (s_client != NULL)
    {
        esp_http_client_cleanup(s_client);
        s_client = NULL;
    }
}

bool server_client_write(const char* data, size_t size)
{
    return esp_http_client_write(s_client, data, (int)size) == (int)size;
}

const char* server_client_get_etag(void)
{
    return s_etag;
}

const char* server_client_get_location(void)
{
    return s_location;
}
