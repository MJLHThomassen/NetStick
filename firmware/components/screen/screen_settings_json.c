#include "screen_settings_json.h"

#include <stddef.h>
#include <string.h>

// The web page of the stick and the server use the same names. Pages without a name are always on.
static const char* const PAGE_NAMES[SCREEN_PAGE_COUNT] = {
    [SCREEN_PAGE_LINKS] = "links",
    [SCREEN_PAGE_WIFI] = "wifi",
    [SCREEN_PAGE_SERVER] = "server",
    [SCREEN_PAGE_SPACE] = "space",
    [SCREEN_PAGE_FILE] = "file",
    [SCREEN_PAGE_OPEN] = "open",
    [SCREEN_PAGE_NAME] = "name",
};

screen_page_t screen_settings_find_page(const char* name)
{
    for (screen_page_t page = 0; page < SCREEN_PAGE_COUNT; page++)
    {
        if (PAGE_NAMES[page] != NULL && strcmp(PAGE_NAMES[page], name) == 0)
        {
            return page;
        }
    }

    return SCREEN_PAGE_COUNT;
}

cJSON* screen_settings_to_json(void)
{
    screen_settings_t settings = screen_settings_read();
    cJSON* json = cJSON_CreateObject();
    cJSON_AddNumberToObject(json, "turn", settings.turn);
    cJSON_AddNumberToObject(json, "seconds", settings.seconds);

    cJSON* hidden = cJSON_AddArrayToObject(json, "hidden");
    for (screen_page_t page = 0; page < SCREEN_PAGE_COUNT; page++)
    {
        if (PAGE_NAMES[page] != NULL && !screen_settings_has_page(&settings, page))
        {
            cJSON_AddItemToArray(hidden, cJSON_CreateString(PAGE_NAMES[page]));
        }
    }

    return json;
}

bool screen_settings_from_json(const cJSON* json, screen_settings_t* settings)
{
    const cJSON* turn = cJSON_GetObjectItem(json, "turn");
    const cJSON* seconds = cJSON_GetObjectItem(json, "seconds");
    const cJSON* hidden = cJSON_GetObjectItem(json, "hidden");
    if (!cJSON_IsNumber(turn) || !cJSON_IsNumber(seconds) || !cJSON_IsArray(hidden))
    {
        return false;
    }

    *settings = (screen_settings_t){.turn = turn->valueint, .seconds = seconds->valueint};

    const cJSON* name;
    cJSON_ArrayForEach(name, hidden)
    {
        screen_page_t page =
            cJSON_IsString(name) ? screen_settings_find_page(name->valuestring) : SCREEN_PAGE_COUNT;
        if (page == SCREEN_PAGE_COUNT)
        {
            return false;
        }
        settings->hidden_pages |= 1U << page;
    }

    return screen_settings_is_valid(settings);
}
