#include "sync_find_server.h"

#include <stdio.h>
#include <string.h>

#include <cJSON.h>

#include "server_client.h"

#define HTTP        "http://"
#define HTTPS       "https://"
#define ANSWER_SIZE 2048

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
 * @brief Read the certificate from the answer.
 *
 * @return false if the answer is not valid
 */
static bool parse_answer(const char* text, sync_found_server_t* server)
{
    cJSON* json = cJSON_Parse(text);
    const char* pem = cJSON_GetStringValue(cJSON_GetObjectItem(json, "certificate"));

    size_t size = sizeof(server->certificate);
    bool ok = pem != NULL && pem[0] != '\0' && strlcpy(server->certificate, pem, size) < size;

    cJSON_Delete(json);
    return ok;
}

/**
 * @brief Find a server with an HTTPS address.
 */
static bool find_https(const char* address, sync_found_server_t* server)
{
    strlcpy(server->address, address, sizeof(server->address));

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

    bool ok = status == SERVER_CLIENT_OK && parse_answer(answer.text, server);
    server->has_wrong_certificate = status != SERVER_CLIENT_NO_ANSWER && !ok;
    return ok;
}

/**
 * @brief Use an HTTP address. Nothing is encrypted then, so the stick only does this if the user
 * chose it, or if the server doesn't answer with HTTPS.
 */
static void use_http(const char* address, sync_found_server_t* server)
{
    memset(server, 0, sizeof(*server));
    strlcpy(server->address, address, sizeof(server->address));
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
        use_http(entered, server);
        return true;
    }

    char address[SETTINGS_SERVER_SIZE + sizeof(HTTPS)];
    snprintf(address, sizeof(address), "%s%s", HTTPS, entered);
    if (find_https(address, server))
    {
        return true;
    }

    if (server->has_wrong_certificate)
    {
        return false; // this server has HTTPS, so don't use HTTP
    }

    snprintf(address, sizeof(address), "%s%s", HTTP, entered);
    use_http(address, server);
    return true;
}
