#include "sync_pairing.h"

#include <string.h>

#include <cJSON.h>
#include <esp_app_desc.h>
#include <sdkconfig.h>

#include "server_client.h"
#include "settings.h"
#include "sync_about.h"
#include "sync_find_server.h"
#include "sync_own_files.h"
#include "sync_pair_proof.h"
#include "sync_report.h"
#include "sync_retry.h"
#include "sync_state.h"

#define ANSWER_SIZE  512
#define RETRY_WAIT_S 10

// HTTP status codes from 300 to 399 send the stick to another address. From 500 on, something is
// wrong with the server.
#define REDIRECT     300
#define SERVER_ERROR 500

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
 * @brief Send the proof that the stick knows the code.
 *
 * @return The HTTP status code
 */
static int send_proof(const sync_pair_proof_t* proof, pair_answer_t* answer)
{
    char proof_text[SYNC_PAIR_PROOF_TEXT_SIZE];
    if (!sync_pair_proof_make(proof, proof_text))
    {
        return SERVER_CLIENT_NO_ANSWER;
    }

    cJSON* json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "nonce", proof->nonce);
    cJSON_AddStringToObject(json, "proof", proof_text);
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
 * @brief Read the token and the name from the answer, and check the proof of the server.
 *
 * @return false if this is not the server that made the code
 */
static bool parse_answer(const char* text, const sync_pair_proof_t* proof, pair_result_t* result)
{
    cJSON* json = cJSON_Parse(text);
    const char* token = cJSON_GetStringValue(cJSON_GetObjectItem(json, "token"));
    const char* stick_name = cJSON_GetStringValue(cJSON_GetObjectItem(json, "name"));

    const char* server_proof = cJSON_GetStringValue(cJSON_GetObjectItem(json, "proof"));

    bool ok = token != NULL && token[0] != '\0' && server_proof != NULL &&
              strlcpy(result->token, token, sizeof(result->token)) < sizeof(result->token) &&
              sync_pair_proof_is_right(proof, token, server_proof);
    strlcpy(result->stick_name, stick_name != NULL ? stick_name : "", sizeof(result->stick_name));

    cJSON_Delete(json);
    return ok;
}

/**
 * @brief Save the server. The token comes last, because the stick is paired when there is a token.
 */
static bool save_result(const sync_found_server_t* server, const pair_result_t* result)
{
    return settings_save(SETTINGS_KEY_SERVER, server->address) &&
           settings_save(SETTINGS_KEY_CERTIFICATE, server->certificate) &&
           settings_save(SETTINGS_KEY_STICK_NAME, result->stick_name) &&
           settings_save(SETTINGS_KEY_TOKEN, result->token);
}

bool sync_pairing_is_requested(void)
{
    char code[SETTINGS_CODE_SIZE];
    return settings_read(SETTINGS_KEY_NEW_CODE, code, sizeof(code));
}

/**
 * @brief Show why the stick can't reach the server.
 *
 * @return Seconds until the next try
 */
static int try_again_later(const char* address, bool has_wrong_certificate)
{
    const char* message = has_wrong_certificate
                              ? "The certificate of %s is not valid. The stick will try again."
                              : "The stick can't reach %s. It will try again.";
    sync_state_set(SYNC_STATE_NO_ANSWER, message, address);
    return RETRY_WAIT_S;
}

/**
 * @brief Find the server to pair with. If the dashboard gave its certificate, only use that one.
 */
static bool find_new_server(const char* entered, sync_found_server_t* server)
{
    memset(server, 0, sizeof(*server));

    if (settings_read(
            SETTINGS_KEY_NEW_CERTIFICATE, server->certificate, sizeof(server->certificate)
        ))
    {
        strlcpy(server->address, entered, sizeof(server->address));
        return true;
    }

    return sync_find_server(entered, server);
}

/**
 * @brief Get a message for the user about why pairing failed.
 */
static const char* get_problem(int status)
{
    if (status == SERVER_CLIENT_OK)
    {
        return "This is not the server that made the code.";
    }

    if (status >= REDIRECT && status < REDIRECT + 100)
    {
        return "This server has another address. Try it with https:// in front.";
    }

    return server_client_get_error();
}

int sync_pairing_run(void)
{
    char entered[SETTINGS_SERVER_SIZE];
    char code[SETTINGS_CODE_SIZE];
    settings_read(SETTINGS_KEY_NEW_SERVER, entered, sizeof(entered));
    settings_read(SETTINGS_KEY_NEW_CODE, code, sizeof(code));

    // After a try without an answer, keep saying that until there is one.
    if (sync_get_state() != SYNC_STATE_NO_ANSWER)
    {
        sync_state_set(SYNC_STATE_PAIRING, "Pairing with %s", entered);
    }

    sync_found_server_t server;
    if (!find_new_server(entered, &server))
    {
        return try_again_later(entered, server.has_wrong_certificate);
    }

    sync_pair_proof_t proof;
    pair_answer_t answer = {0};
    server_client_set_server(server.address, "", server.certificate);
    int status = sync_pair_proof_start(code, server.certificate, &proof)
                     ? send_proof(&proof, &answer)
                     : SERVER_CLIENT_NO_ANSWER;

    // A reverse proxy answers with an error like 502 while the server restarts.
    if (status == SERVER_CLIENT_NO_ANSWER || status >= SERVER_ERROR)
    {
        return try_again_later(server.address, false);
    }

    settings_remove(SETTINGS_KEY_NEW_CODE); // a code only works once
    settings_remove(SETTINGS_KEY_NEW_CERTIFICATE);

    pair_result_t result;
    bool ok = status == SERVER_CLIENT_OK && parse_answer(answer.text, &proof, &result) &&
              save_result(&server, &result);
    sync_pairing_use_saved_server();

    if (!ok)
    {
        sync_state_set(SYNC_STATE_NOT_PAIRED, "Pairing failed. %s", get_problem(status));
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

/**
 * @brief Keep a stick paired that older firmware paired. That saved the real address somewhere else.
 */
static void move_old_address(void)
{
    char server[SETTINGS_SERVER_SIZE];

    if (settings_read(SETTINGS_KEY_SECURE_SERVER, server, sizeof(server)) &&
        settings_save(SETTINGS_KEY_SERVER, server))
    {
        settings_remove(SETTINGS_KEY_SECURE_SERVER);
    }
}

void sync_pairing_use_saved_server(void)
{
    char server[SETTINGS_SERVER_SIZE];
    char token[SETTINGS_TOKEN_SIZE];
    char certificate[SETTINGS_CERTIFICATE_SIZE];

    move_old_address();
    settings_read(SETTINGS_KEY_SERVER, server, sizeof(server));
    settings_read(SETTINGS_KEY_TOKEN, token, sizeof(token));
    settings_read(SETTINGS_KEY_CERTIFICATE, certificate, sizeof(certificate));
    server_client_set_server(server, token, certificate);
}
