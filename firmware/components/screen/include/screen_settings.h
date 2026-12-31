#ifndef SCREEN_SETTINGS_H
#define SCREEN_SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

// What the user can choose about the screen.

#define SCREEN_SETTINGS_MIN_SECONDS 3
#define SCREEN_SETTINGS_MAX_SECONDS 60

/**
 * @brief The pages that take turns. The screen shows them in this order.
 */
typedef enum screen_page_e
{
    SCREEN_PAGE_PROBLEM, // changes or new firmware are waiting, or the last update failed
    SCREEN_PAGE_LINKS,   // the machine, the Wi-Fi and the server
    SCREEN_PAGE_WIFI,
    SCREEN_PAGE_SETUP, // how to choose another Wi-Fi network
    SCREEN_PAGE_SERVER,
    SCREEN_PAGE_SPACE,
    SCREEN_PAGE_FILE, // the newest file
    SCREEN_PAGE_OPEN, // how to open the page of the stick
    SCREEN_PAGE_NAME,
    SCREEN_PAGE_FIRMWARE, // new firmware is available
    SCREEN_PAGE_COUNT,
} screen_page_t;

typedef struct screen_settings_s
{
    int turn;              // 0, 90, 180 or 270 degrees
    int seconds;           // how long every page stays
    uint32_t hidden_pages; // a bit for every page that the user doesn't want to see
} screen_settings_t;

/**
 * @brief Read the settings of the screen.
 *
 * @return The settings, or the normal ones if the user didn't change them
 */
screen_settings_t screen_settings_read(void);

/**
 * @brief Check if the turn and the seconds are allowed.
 *
 * @param[in] settings The settings
 *
 * @return true if they are
 */
bool screen_settings_is_valid(const screen_settings_t* settings);

/**
 * @brief Save the settings of the screen. The screen uses them right away.
 *
 * @param[in] settings The settings
 *
 * @return false if they are wrong or can't be saved
 */
bool screen_settings_save(const screen_settings_t* settings);

/**
 * @brief Check if the user wants to see a page.
 *
 * @param[in] settings The settings
 * @param[in] page The page
 *
 * @return false if the user turned it off
 */
bool screen_settings_has_page(const screen_settings_t* settings, screen_page_t page);

#endif // SCREEN_SETTINGS_H
