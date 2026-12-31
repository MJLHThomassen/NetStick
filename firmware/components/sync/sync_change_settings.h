#ifndef SYNC_CHANGE_SETTINGS_H
#define SYNC_CHANGE_SETTINGS_H

#include <stdbool.h>

#include <cJSON.h>

/**
 * @brief Change the settings that the user changed in the dashboard.
 *
 * If one of them is wrong, nothing changes.
 *
 * @param[in] json The new settings: "name", "hostname" and "screen". All of them are optional.
 * @param[out] needs_restart Gets true if the stick has to restart to use them
 *
 * @return NULL if it worked, or a message for the user
 */
const char* sync_change_settings(const cJSON* json, bool* needs_restart);

#endif // SYNC_CHANGE_SETTINGS_H
