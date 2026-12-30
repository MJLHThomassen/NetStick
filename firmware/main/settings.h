#pragma once
#include <stdbool.h>
#include <stddef.h>

#define SSID_MAX   32
#define PASS_MAX   64
#define SERVER_MAX 200
#define CODE_MAX   20
#define TOKEN_MAX  128
#define NAME_MAX_LEN 128

// Keys. Everything is stored as text in the chip's own flash, not on the drive.
#define SET_SSID       "ssid"
#define SET_PASS       "pass"
#define SET_SERVER     "server"
#define SET_TOKEN      "token"
#define SET_NAME       "name"
#define SET_NEW_SERVER "new_server"
#define SET_NEW_CODE   "new_code"
#define SET_FORMATTED  "formatted"

/** Open the settings. Call this first. */
void settings_init(void);

/**
 * Read a setting.
 * @return true if it exists. If not, value is an empty string.
 */
bool settings_get(const char *key, char *value, size_t size);

/**
 * Save a setting. NULL or an empty string removes it.
 * @return true if it was saved
 */
bool settings_set(const char *key, const char *value);
