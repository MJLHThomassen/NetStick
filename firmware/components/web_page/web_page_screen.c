#include "web_page_screen.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "screen.h"
#include "screen_settings.h"
#include "screen_settings_json.h"
#include "web_page_json.h"

#define QUERY_SIZE 32
#define NAME_SIZE  8

void web_page_screen_add_status(cJSON* json)
{
    if (screen_is_available())
    {
        cJSON_AddItemToObject(json, "screen", screen_settings_to_json());
    }
}

esp_err_t web_page_screen_handle_post(httpd_req_t* request)
{
    cJSON* json = web_page_json_receive(request);
    if (json == NULL)
    {
        return ESP_OK; // the error is already sent
    }

    screen_settings_t settings;
    bool is_saved = screen_settings_from_json(json, &settings) && screen_settings_save(&settings);
    cJSON_Delete(json);

    if (!is_saved)
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_BAD_REQUEST, "The stick can't save this."
        );
    }

    return web_page_json_send_ok(request);
}

/**
 * @brief Read which picture the browser wants.
 *
 * @return The page, or SCREEN_PAGE_COUNT if there is no such page
 */
static screen_page_t read_picture_query(httpd_req_t* request, bool* is_upright)
{
    char query[QUERY_SIZE];
    char name[NAME_SIZE];
    char upright[NAME_SIZE];

    if (httpd_req_get_url_query_str(request, query, sizeof(query)) != ESP_OK ||
        httpd_query_key_value(query, "page", name, sizeof(name)) != ESP_OK)
    {
        return SCREEN_PAGE_COUNT;
    }

    *is_upright = httpd_query_key_value(query, "upright", upright, sizeof(upright)) == ESP_OK &&
                  strcmp(upright, "1") == 0;
    return screen_settings_find_page(name);
}

esp_err_t web_page_screen_handle_get_picture(httpd_req_t* request)
{
    bool is_upright = false;
    screen_page_t page = read_picture_query(request, &is_upright);
    if (page == SCREEN_PAGE_COUNT)
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_BAD_REQUEST, "The screen doesn't have this page."
        );
    }

    const size_t size = SCREEN_PIXEL_COUNT * sizeof(uint16_t);
    uint16_t* pixels = malloc(size);
    if (pixels == NULL)
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_BUSY, "The stick is busy. Try again."
        );
    }

    esp_err_t result;
    if (screen_draw_preview(page, is_upright, pixels))
    {
        httpd_resp_set_type(request, "application/octet-stream");
        httpd_resp_set_hdr(request, "Cache-Control", "no-store");
        result = httpd_resp_send(request, (const char*)pixels, (ssize_t)size);
    }
    else
    {
        result = web_page_json_send_error(
            request, WEB_PAGE_JSON_NOT_FOUND, "This page has nothing to show now."
        );
    }

    free(pixels);
    return result;
}
