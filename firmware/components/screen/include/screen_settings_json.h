#ifndef SCREEN_SETTINGS_JSON_H
#define SCREEN_SETTINGS_JSON_H

#include <stdbool.h>

#include <cJSON.h>

#include "screen_settings.h"

// The settings of the screen as JSON, for the web page and the server:
//   {"turn":90,"seconds":5,"hidden":["file"]}

/**
 * @brief Find a page by its name in the JSON.
 *
 * @param[in] name For example "wifi"
 *
 * @return The page, or SCREEN_PAGE_COUNT if there is no page with this name
 */
screen_page_t screen_settings_find_page(const char* name);

/**
 * @brief Make JSON of the saved settings.
 *
 * @return The JSON. Free it with cJSON_Delete(), or add it to other JSON.
 */
cJSON* screen_settings_to_json(void);

/**
 * @brief Read settings from JSON. This doesn't save them.
 *
 * @param[in] json The JSON
 * @param[out] settings Gets the settings
 *
 * @return false if something is missing or wrong
 */
bool screen_settings_from_json(const cJSON* json, screen_settings_t* settings);

#endif // SCREEN_SETTINGS_JSON_H
