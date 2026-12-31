#include "web_page_screen.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "screen.h"
#include "screen_settings.h"
#include "web_page_json.h"

// page/screen.js uses the same names. Pages without a name are always on.
static const char* const PAGE_NAMES[SCREEN_PAGE_COUNT] = {
    [SCREEN_PAGE_LINKS] = "links",
    [SCREEN_PAGE_WIFI] = "wifi",
    [SCREEN_PAGE_SERVER] = "server",
    [SCREEN_PAGE_SPACE] = "space",
    [SCREEN_PAGE_FILE] = "file",
    [SCREEN_PAGE_OPEN] = "open",
    [SCREEN_PAGE_NAME] = "name",
};

/**
 * @brief Find a page by its name.
 *
 * @return The page, or SCREEN_PAGE_COUNT if there is no page with this name
 */
static screen_page_t find_page(const char* name)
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

void web_page_screen_add_status(cJSON* json)
{
    if (!screen_is_available())
    {
        return;
    }

    screen_settings_t settings = screen_settings_read();
    cJSON* screen = cJSON_AddObjectToObject(json, "screen");
    cJSON_AddNumberToObject(screen, "turn", settings.turn);
    cJSON_AddNumberToObject(screen, "seconds", settings.seconds);

    cJSON* hidden = cJSON_AddArrayToObject(screen, "hidden");
    for (screen_page_t page = 0; page < SCREEN_PAGE_COUNT; page++)
    {
        if (PAGE_NAMES[page] != NULL && !screen_settings_has_page(&settings, page))
        {
            cJSON_AddItemToArray(hidden, cJSON_CreateString(PAGE_NAMES[page]));
        }
    }
}

/**
 * @brief Read the settings from JSON.
 *
 * @return false if something is missing or wrong
 */
static bool read_settings(const cJSON* json, screen_settings_t* settings)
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
            cJSON_IsString(name) ? find_page(name->valuestring) : SCREEN_PAGE_COUNT;
        if (page == SCREEN_PAGE_COUNT)
        {
            return false;
        }
        settings->hidden_pages |= 1U << page;
    }

    return true;
}

esp_err_t web_page_screen_handle_post(httpd_req_t* request)
{
    cJSON* json = web_page_json_receive(request);
    if (json == NULL)
    {
        return ESP_OK; // the error is already sent
    }

    screen_settings_t settings;
    bool is_saved = read_settings(json, &settings) && screen_settings_save(&settings);
    cJSON_Delete(json);

    if (!is_saved)
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_BAD_REQUEST, "The stick can't save this."
        );
    }

    return web_page_json_send_ok(request);
}
