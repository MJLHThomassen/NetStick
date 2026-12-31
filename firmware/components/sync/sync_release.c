#include "sync_release.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include <sdkconfig.h>

#include "github_client.h"

#define PATH        "latest/download/firmware.json"
#define ANSWER_SIZE 8192

typedef struct answer_s
{
    size_t length;
    char text[ANSWER_SIZE];
} answer_t;

/**
 * @brief Keep the answer. Stops if it is too long.
 */
static bool receive_answer(void* argument, const char* data, size_t size)
{
    answer_t* answer = argument;
    if (size >= sizeof(answer->text) - answer->length)
    {
        return false;
    }

    memcpy(&answer->text[answer->length], data, size);
    answer->length += size;
    answer->text[answer->length] = '\0';
    return true;
}

/**
 * @brief Download firmware.json.
 *
 * @return The JSON, or NULL. Free it with cJSON_Delete().
 */
static cJSON* download_json(void)
{
    answer_t* answer = calloc(1, sizeof(*answer));
    if (answer == NULL)
    {
        return NULL;
    }

    const github_client_request_t request = {
        .path = PATH,
        .receive = receive_answer,
        .argument = answer,
    };
    bool ok = github_client_download(&request) == GITHUB_CLIENT_OK;
    cJSON* json = ok ? cJSON_Parse(answer->text) : NULL;
    free(answer);
    return json;
}

/**
 * @brief Make the JSON for the web page, with what is new since the version on this stick.
 *
 * @return The JSON, or NULL. Free it with free().
 */
static char* make_news(const char* version, const cJSON* notes)
{
    cJSON* json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "version", version);
    cJSON* news = cJSON_AddArrayToObject(json, "notes");

    const cJSON* note;
    cJSON_ArrayForEach(note, notes)
    {
        const char* note_version = cJSON_GetStringValue(cJSON_GetObjectItem(note, "version"));
        if (note_version != NULL && firmware_update_image_is_new(note_version))
        {
            cJSON_AddItemToArray(news, cJSON_Duplicate(note, true));
        }
    }

    char* text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    return text;
}

static bool copy_text(const char* value, char* text, size_t size)
{
    return value != NULL && value[0] != '\0' && strlcpy(text, value, size) < size;
}

bool sync_release_parse_image(
    const cJSON* json, const char* version, firmware_update_image_t* image
)
{
    const cJSON* size = cJSON_GetObjectItem(json, "size");
    const char* sha = cJSON_GetStringValue(cJSON_GetObjectItem(json, "sha256"));
    const char* signature = cJSON_GetStringValue(cJSON_GetObjectItem(json, "signature"));

    if (!cJSON_IsNumber(size) || size->valueint <= 0)
    {
        return false;
    }

    image->size = (uint32_t)size->valueint;
    return copy_text(version, image->version, sizeof(image->version)) &&
           copy_text(sha, image->sha, sizeof(image->sha)) &&
           copy_text(signature, image->signature, sizeof(image->signature));
}

bool sync_release_get(sync_release_t* release)
{
    *release = (sync_release_t){0};

    cJSON* json = download_json();
    const char* version = cJSON_GetStringValue(cJSON_GetObjectItem(json, "version"));
    bool ok = version != NULL;

    // A release doesn't have to be there for every board.
    const cJSON* board =
        cJSON_GetObjectItem(cJSON_GetObjectItem(json, "boards"), CONFIG_NETSTICK_BOARD_ID);

    if (ok && board != NULL && firmware_update_image_is_new(version))
    {
        ok = sync_release_parse_image(board, version, &release->image);
        release->news = ok ? make_news(version, cJSON_GetObjectItem(json, "notes")) : NULL;
    }

    cJSON_Delete(json);
    return ok;
}
