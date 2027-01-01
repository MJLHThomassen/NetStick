#include "sync_certificate.h"

#include <stdio.h>
#include <string.h>

#include <cJSON.h>

#include "server_client.h"

#define HTTP        "http://"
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
 * @brief Make the HTTPS address, for example "https://192.168.1.10:7843".
 *
 * @return false if it is too long
 */
static bool make_address(const char* server, int port, char* address, size_t size)
{
    const char* host = &server[strlen(HTTP)];
    int length = snprintf(address, size, "https://%.*s:%d", (int)get_host_length(host), host, port);
    return length > 0 && (size_t)length < size;
}

/**
 * @brief Read the port and the certificate from the answer.
 *
 * @return false if the answer is not valid
 */
static bool parse_answer(const char* text, const char* server, sync_certificate_t* certificate)
{
    cJSON* json = cJSON_Parse(text);
    const cJSON* port = cJSON_GetObjectItem(json, "port");
    const char* pem = cJSON_GetStringValue(cJSON_GetObjectItem(json, "certificate"));

    bool ok =
        cJSON_IsNumber(port) && port->valueint > 0 && port->valueint <= MAX_PORT && pem != NULL &&
        pem[0] != '\0' &&
        strlcpy(certificate->text, pem, sizeof(certificate->text)) < sizeof(certificate->text) &&
        make_address(server, port->valueint, certificate->address, sizeof(certificate->address));

    cJSON_Delete(json);
    return ok;
}

bool sync_certificate_get(const char* server, sync_certificate_t* certificate)
{
    memset(certificate, 0, sizeof(*certificate));

    // The user can also enter an HTTPS address, of a server with a certificate from a provider.
    if (strncmp(server, HTTP, strlen(HTTP)) != 0)
    {
        return true;
    }

    certificate_answer_t answer = {0};
    const server_client_request_t request = {
        .path = "/api/device/certificate",
        .expected_status = SERVER_CLIENT_OK,
        .receive = receive_answer,
        .argument = &answer,
    };
    server_client_set_server(server, "", "");
    int status = server_client_send(&request);

    if (status == SERVER_CLIENT_OK && !parse_answer(answer.text, server, certificate))
    {
        memset(certificate, 0, sizeof(*certificate));
    }

    return status != SERVER_CLIENT_NO_ANSWER;
}
