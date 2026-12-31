#include "sync_change_settings.h"

#include <stddef.h>
#include <string.h>

#include "network.h"
#include "screen.h"
#include "screen_settings_json.h"
#include "settings.h"

#define CANT_SAVE "The stick can't save this."

/**
 * @brief Check the name and the screen. network_set_hostname() checks the hostname.
 *
 * @param[in] name The new name, or NULL
 * @param[in] screen_json The new settings of the screen, or NULL
 * @param[out] screen Gets the settings of the screen
 *
 * @return NULL if they are right, or a message for the user
 */
static const char* check(const char* name, const cJSON* screen_json, screen_settings_t* screen)
{
    if (name != NULL && (name[0] == '\0' || strlen(name) >= SETTINGS_STICK_NAME_SIZE))
    {
        return "The stick can't use this name.";
    }

    if (screen_json == NULL)
    {
        return NULL;
    }

    if (!screen_is_available())
    {
        return "This stick has no screen.";
    }

    return screen_settings_from_json(screen_json, screen) ? NULL
                                                          : "The settings of the screen are wrong.";
}

const char* sync_change_settings(const cJSON* json, bool* needs_restart)
{
    const char* name = cJSON_GetStringValue(cJSON_GetObjectItem(json, "name"));
    const char* hostname = cJSON_GetStringValue(cJSON_GetObjectItem(json, "hostname"));
    const cJSON* screen_json = cJSON_GetObjectItem(json, "screen");
    screen_settings_t screen;

    const char* problem = check(name, screen_json, &screen);
    if (problem != NULL)
    {
        return problem;
    }

    // The server can send the same task again. Don't restart again for a name that is already used.
    if (hostname != NULL && strcmp(hostname, network_get_hostname()) != 0)
    {
        problem = network_set_hostname(hostname);
        if (problem != NULL)
        {
            return problem;
        }
        *needs_restart = true;
    }

    if (screen_json != NULL && !screen_settings_save(&screen))
    {
        return CANT_SAVE;
    }

    if (name != NULL && !settings_save(SETTINGS_KEY_STICK_NAME, name))
    {
        return CANT_SAVE;
    }

    return NULL;
}
