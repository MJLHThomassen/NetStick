#include "sync_pairing.h"

#include <string.h>

#include <cJSON.h>
#include <esp_app_desc.h>
#include <sdkconfig.h>

#include "server_client.h"
#include "settings.h"
#include "sync_about.h"
#include "sync_certificate.h"
#include "sync_own_files.h"
#include "sync_report.h"
#include "sync_retry.h"
#include "sync_state.h"

#define ANSWER_SIZE  512
#define RETRY_WAIT_S 10

/**
 * @brief The answer from the server.
 */
typedef struct pair_answer_s
{
    char text[ANSWER_SIZE];
    size_t length;
} pair_answer_t;

/**
 * @brief What the server gives after pairing.
 */
typedef struct pair_result_s
{
    char token[SETTINGS_TOKEN_SIZE];
    char stick_name[SETTINGS_STICK_NAME_SIZE];
} pair_result_t;

static bool receive_answer(void* argument, const char* data, size_t size)
{
    pair_answer_t* answer = argument;

    if (answer->length + size >= sizeof(answer->text))
    {
        return false;
    }

    memcpy(&answer->text[answer->length], data, size);
    answer->length += size;
    answer->text[answer->length] = '\0';
    return true;
}

/**
 * @brief Send the code to the server.
 *
 * @return The HTTP status code
 */
static int send_code(pair_answer_t* answer)
{
    char code[SETTINGS_CODE_SIZE];
    settings_read(SETTINGS_KEY_NEW_CODE, code, sizeof(code));

    cJSON* json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "code", code);
    cJSON_AddStringToObject(json, "board", CONFIG_NETSTICK_BOARD_NAME);
    cJSON_AddStringToObject(json, "firmware", esp_app_get_description()->version);
    char* text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (text == NULL)
    {
        return SERVER_CLIENT_NO_ANSWER;
    }

    const server_client_request_t request = {
        .path = "/api/device/pair",
        .json = text,
        .expected_status = SERVER_CLIENT_OK,
        .receive = receive_answer,
        .argument = answer,
    };
    int status = server_client_send(&request);
    cJSON_free(text);
    return status;
}

/**
 * @brief Read the token and the name from the answer.
 *
 * @return false if there is no token
 */
static bool parse_answer(const char* text, pair_result_t* result)
{
    cJSON* json = cJSON_Parse(text);
    const char* token = cJSON_GetStringValue(cJSON_GetObjectItem(json, "token"));
    const char* stick_name = cJSON_GetStringValue(cJSON_GetObjectItem(json, "name"));

    bool ok = token != NULL && token[0] != '\0' &&
              strlcpy(result->token, token, sizeof(result->token)) < sizeof(result->token);
    strlcpy(result->stick_name, stick_name != NULL ? stick_name : "", sizeof(result->stick_name));

    cJSON_Delete(json);
    return ok;
}

/**
 * @brief Save the server. The token comes last, because the stick is paired when there is a token.
 */
static bool save_result(
    const char* server, const sync_certificate_t* certificate, const pair_result_t* result
)
{
    return settings_save(SETTINGS_KEY_SERVER, server) &&
           settings_save(SETTINGS_KEY_SECURE_SERVER, certificate->address) &&
           settings_save(SETTINGS_KEY_CERTIFICATE, certificate->text) &&
           settings_save(SETTINGS_KEY_STICK_NAME, result->stick_name) &&
           settings_save(SETTINGS_KEY_TOKEN, result->token);
}

bool sync_pairing_is_requested(void)
{
    char code[SETTINGS_CODE_SIZE];
    return settings_read(SETTINGS_KEY_NEW_CODE, code, sizeof(code));
}

/**
 * @brief Show that the server doesn't answer.
 *
 * @return Seconds until the next try
 */
static int try_again_later(const char* address)
{
    sync_state_set(SYNC_STATE_NO_ANSWER, "The stick can't reach %s. It will try again.", address);
    return RETRY_WAIT_S;
}

int sync_pairing_run(void)
{
    char server[SETTINGS_SERVER_SIZE];
    settings_read(SETTINGS_KEY_NEW_SERVER, server, sizeof(server));

    // After a try without an answer, keep saying that until there is one.
    if (sync_get_state() != SYNC_STATE_NO_ANSWER)
    {
        sync_state_set(SYNC_STATE_PAIRING, "Pairing with %s", server);
    }

    sync_certificate_t certificate;
    if (!sync_certificate_get(server, &certificate))
    {
        return try_again_later(server);
    }

    const char* address = certificate.address[0] != '\0' ? certificate.address : server;
    pair_answer_t answer = {0};
    server_client_set_server(address, "", certificate.text);
    int status = send_code(&answer);

    if (status == SERVER_CLIENT_NO_ANSWER)
    {
        return try_again_later(address);
    }

    settings_remove(SETTINGS_KEY_NEW_CODE); // a code only works once

    pair_result_t result;
    bool ok = status == SERVER_CLIENT_OK && parse_answer(answer.text, &result) &&
              save_result(server, &certificate, &result);
    sync_pairing_use_saved_server();

    if (!ok)
    {
        const char* reason = status == SERVER_CLIENT_OK ? "This is not a NetStick server."
                                                        : server_client_get_error();
        sync_state_set(SYNC_STATE_NOT_PAIRED, "Pairing failed. %s", reason);
        return 0;
    }

    // The new server doesn't know anything about this stick yet.
    sync_report_request();
    sync_own_files_reset();
    sync_about_reset();
    sync_retry_clear();
    sync_state_set(SYNC_STATE_CONNECTING, "Paired as %s", result.stick_name);
    return 0;
}

void sync_pairing_use_saved_server(void)
{
    char server[SETTINGS_SERVER_SIZE];
    char token[SETTINGS_TOKEN_SIZE];
    char certificate[SETTINGS_CERTIFICATE_SIZE];

    if (!settings_read(SETTINGS_KEY_SECURE_SERVER, server, sizeof(server)))
    {
        settings_read(SETTINGS_KEY_SERVER, server, sizeof(server));
    }

    settings_read(SETTINGS_KEY_TOKEN, token, sizeof(token));
    settings_read(SETTINGS_KEY_CERTIFICATE, certificate, sizeof(certificate));
    server_client_set_server(server, token, certificate);
}
