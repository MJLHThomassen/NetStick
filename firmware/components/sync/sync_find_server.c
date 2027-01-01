#include "sync_find_server.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include <cJSON.h>

#include "server_client.h"

#define HTTP        "http://"
#define HTTPS       "https://"
#define ANSWER_SIZE 2048
#define MAX_PORT    65535

/**
 * @brief The answer from the server.
 */
typedef struct certificate_answer_s
{
    char text[ANSWER_SIZE];
    size_t length;
} certificate_answer_t;

static bool receive_answer(void* argument, const char* data, size_t size)
{
    certificate_answer_t* answer = argument;

    // Something that is too long is not from a NetStick server. Ignore the rest.
    size_t room = sizeof(answer->text) - 1 - answer->length;
    size_t part = size < room ? size : room;

    memcpy(&answer->text[answer->length], data, part);
    answer->length += part;
    answer->text[answer->length] = '\0';
    return true;
}

/**
 * @brief Get the length of the name or IP address at the start of a text, without the port.
 */
static size_t get_host_length(const char* host)
{
    // An IPv6 address has colons too, so it is between [ and ].
    const char* end = host[0] == '[' ? strchr(host, ']') : NULL;
    return end != NULL ? (size_t)(end - host) + 1 : strcspn(host, ":/");
}

/**
 * @brief Check if an address starts with "http://" or "https://".
 */
static bool starts_with(const char* address, const char* start)
{
    return strncmp(address, start, strlen(start)) == 0;
}

/**
 * @brief Ask a server for its own certificate.
 *
 * @return The HTTP status code
 */
static int ask_for_certificate(certificate_answer_t* answer)
{
    memset(answer, 0, sizeof(*answer));
    const server_client_request_t request = {
        .path = "/api/device/certificate",
        .expected_status = SERVER_CLIENT_OK,
        .receive = receive_answer,
        .argument = answer,
    };
    return server_client_send(&request);
}

/**
 * @brief Read the certificate and the HTTPS port from the answer.
 *
 * @return The port, or 0 if the answer is not valid
 */
static int parse_answer(const char* text, sync_found_server_t* server)
{
    cJSON* json = cJSON_Parse(text);
    const cJSON* port = cJSON_GetObjectItem(json, "port");
    const char* pem = cJSON_GetStringValue(cJSON_GetObjectItem(json, "certificate"));

    bool ok = cJSON_IsNumber(port) && port->valueint > 0 && port->valueint <= MAX_PORT &&
              pem != NULL &&
              strlcpy(server->certificate, pem, sizeof(server->certificate)) <
                  sizeof(server->certificate);
    int number = ok && pem[0] != '\0' ? port->valueint : 0;

    cJSON_Delete(json);
    return number;
}

/**
 * @brief Find a server with an HTTPS address.
 */
static bool find_https(const char* address, sync_found_server_t* server)
{
    strlcpy(server->address, address, sizeof(server->address));
    strlcpy(server->link, address, sizeof(server->link));

    certificate_answer_t answer;
    server_client_set_server(address, "", "");
    if (ask_for_certificate(&answer) != SERVER_CLIENT_NO_ANSWER)
    {
        return true; // the certificate is from a provider that the stick knows
    }

    // Maybe the server made its own certificate. Get it, and see later if it is the right one.
    server_client_accept_any_certificate();
    int status = ask_for_certificate(&answer);
    server_client_set_server(address, "", "");

    bool ok = status == SERVER_CLIENT_OK && parse_answer(answer.text, server) != 0;
    server->has_wrong_certificate = status != SERVER_CLIENT_NO_ANSWER && !ok;
    return ok;
}

/**
 * @brief Check if a server sends the stick to an HTTPS address with the same name.
 *
 * A reverse proxy does that. The stick doesn't go to another name, because the user didn't enter it.
 *
 * @param[in] host The name that the user entered, without "http://"
 * @param[out] address Gets the HTTPS address, without the path
 */
static bool is_sent_to_https(const char* host, char* address, size_t size)
{
    const char* location = server_client_get_location();
    size_t length = get_host_length(host);

    if (!starts_with(location, HTTPS))
    {
        return false;
    }

    const char* new_host = &location[strlen(HTTPS)];
    if (get_host_length(new_host) != length || strncasecmp(new_host, host, length) != 0)
    {
        return false;
    }

    int new_length = (int)(strlen(HTTPS) + strcspn(new_host, "/?#"));
    return snprintf(address, size, "%.*s", new_length, location) < (int)size;
}

/**
 * @brief Find a server with an HTTP address. Uses HTTPS if the server has that too.
 */
static bool find_http(const char* address, sync_found_server_t* server)
{
    const char* host = &address[strlen(HTTP)];

    certificate_answer_t answer;
    server_client_set_server(address, "", "");
    int status = ask_for_certificate(&answer);
    if (status == SERVER_CLIENT_NO_ANSWER)
    {
        return false;
    }

    char https_address[SETTINGS_SERVER_SIZE];
    if (is_sent_to_https(host, https_address, sizeof(https_address)))
    {
        return find_https(https_address, server);
    }

    strlcpy(server->address, address, sizeof(server->address));
    strlcpy(server->link, address, sizeof(server->link));

    int port = status == SERVER_CLIENT_OK ? parse_answer(answer.text, server) : 0;
    if (port == 0)
    {
        server->certificate[0] = '\0';
        return true; // this server only has HTTP
    }

    int length = snprintf(
        server->address,
        sizeof(server->address),
        "%s%.*s:%d",
        HTTPS,
        (int)get_host_length(host),
        host,
        port
    );
    return length < (int)sizeof(server->address);
}

bool sync_find_server(const char* entered, sync_found_server_t* server)
{
    memset(server, 0, sizeof(*server));

    if (starts_with(entered, HTTPS))
    {
        return find_https(entered, server);
    }

    if (starts_with(entered, HTTP))
    {
        return find_http(entered, server);
    }

    char address[SETTINGS_SERVER_SIZE + sizeof(HTTPS)];
    snprintf(address, sizeof(address), "%s%s", HTTPS, entered);
    if (find_https(address, server))
    {
        return true;
    }

    // Don't use HTTP for a server that has HTTPS.
    snprintf(address, sizeof(address), "%s%s", HTTP, entered);
    return !server->has_wrong_certificate && find_http(address, server);
}
