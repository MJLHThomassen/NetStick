#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdbool.h>
#include <stddef.h>

// The settings are saved as text in the chip's own flash, not on the drive.
// Every setting has a key (its name) and a size (the longest text, plus 1 for the '\0' at the end).
// Add a new key to settings_factory_reset() too, and to SECRET_KEYS if nobody may read it.

#define SETTINGS_KEY_WIFI_NAME     "ssid"
#define SETTINGS_KEY_WIFI_PASSWORD "pass"
#define SETTINGS_KEY_SERVER        "server"
#define SETTINGS_KEY_SECURE_SERVER "sec_server"  // only from firmware before 0.14.0
#define SETTINGS_KEY_CERTIFICATE   "certificate" // the server's own, if it has one
#define SETTINGS_KEY_TOKEN         "token"
#define SETTINGS_KEY_STICK_NAME    "name"
#define SETTINGS_KEY_NEW_SERVER    "new_server" // to pair with, not paired yet
#define SETTINGS_KEY_NEW_CERTIFICATE                                                               \
    "new_cert" // the certificate of new_server, if the dashboard gave it
#define SETTINGS_KEY_NEW_CODE         "new_code"   // the pairing code for new_server
#define SETTINGS_KEY_ACCESS_KEY       "access_key" // browsers with this key can use the web page
#define SETTINGS_KEY_HOSTNAME         "hostname"   // only exists if the user chose another name
#define SETTINGS_KEY_LAST_IP          "last_ip"    // for the info file, see info_file_text.c
#define SETTINGS_KEY_SCREEN           "screen"     // how the screen looks, see screen_settings.h
#define SETTINGS_KEY_FIRMWARE_STATE   "fw_state"   // these four are for firmware_update.c
#define SETTINGS_KEY_FIRMWARE_TASK    "fw_task"
#define SETTINGS_KEY_FIRMWARE_VERSION "fw_version"
#define SETTINGS_KEY_FIRMWARE_ERROR   "fw_error"
#define SETTINGS_KEY_FORMATTED        "formatted" // exists if the internal flash was formatted

#define SETTINGS_WIFI_NAME_SIZE        33
#define SETTINGS_WIFI_PASSWORD_SIZE    65
#define SETTINGS_SERVER_SIZE           201
#define SETTINGS_TOKEN_SIZE            129
#define SETTINGS_CERTIFICATE_SIZE      1500
#define SETTINGS_STICK_NAME_SIZE       129
#define SETTINGS_CODE_SIZE             33
#define SETTINGS_HOSTNAME_SIZE         33
#define SETTINGS_FORMATTED_SIZE        12
#define SETTINGS_ACCESS_KEY_SIZE       33
#define SETTINGS_SCREEN_SIZE           16
#define SETTINGS_FIRMWARE_STATE_SIZE   8
#define SETTINGS_FIRMWARE_TASK_SIZE    33
#define SETTINGS_FIRMWARE_VERSION_SIZE 18
#define SETTINGS_FIRMWARE_ERROR_SIZE   96

/**
 * @brief Open the settings. Call this before the other functions.
 */
void settings_start(void);

/**
 * @brief Read a setting.
 *
 * @param[in] key One of the SETTINGS_KEY_ names
 * @param[out] value Gets the text, or an empty text if the setting doesn't exist
 * @param[in] size Size of value
 *
 * @return true if the setting exists
 */
bool settings_read(const char* key, char* value, size_t size);

/**
 * @brief Save a setting. An empty text removes it.
 *
 * @param[in] key One of the SETTINGS_KEY_ names
 * @param[in] value The text to save
 *
 * @return true if it was saved
 */
bool settings_save(const char* key, const char* value);

/**
 * @brief Remove a setting.
 *
 * @param[in] key One of the SETTINGS_KEY_ names
 *
 * @return true if the setting doesn't exist anymore
 */
bool settings_remove(const char* key);

/**
 * @brief Encrypt the passwords and keys that are still readable in the flash.
 *
 * The first time, this writes a secret number in the chip, which can't be undone. So call it only
 * when the firmware is known to work, and with Wi-Fi on. Later calls do nothing.
 */
void settings_protect(void);

/**
 * @brief Remove all settings of the user. After this, no settings can be saved until a restart.
 *
 * This keeps SETTINGS_KEY_FORMATTED. Without it the stick thinks that its flash is new, and can
 * format it.
 *
 * @return true if all of them are gone
 */
bool settings_factory_reset(void);

#endif // SETTINGS_H
