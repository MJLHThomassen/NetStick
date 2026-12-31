#ifndef SCREEN_MESSAGE_H
#define SCREEN_MESSAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "screen_state.h"

// Messages fill the whole screen. While there is one, the pages don't take turns.

typedef enum screen_message_e
{
    SCREEN_MESSAGE_NONE,
    SCREEN_MESSAGE_LOGO,
    SCREEN_MESSAGE_RESET,         // the countdown to the factory reset
    SCREEN_MESSAGE_BAD_DRIVE,     // the drive can't be read
    SCREEN_MESSAGE_FIRMWARE_BUSY, // the stick restarts with new firmware
    SCREEN_MESSAGE_UPDATING,
    SCREEN_MESSAGE_UPDATED,
    SCREEN_MESSAGE_ACCESS,           // a phone can get access now
    SCREEN_MESSAGE_FIRMWARE_LOADING, // the stick downloads new firmware
    SCREEN_MESSAGE_JOINING,          // connecting to Wi-Fi after the start
    SCREEN_MESSAGE_SETUP,            // no Wi-Fi network is chosen yet
} screen_message_t;

/**
 * @brief The things that only take a short time.
 */
typedef struct screen_moment_s
{
    int64_t time_ms;         // since the stick started
    bool is_just_updated;    // the drive was updated a few seconds ago
    int reset_seconds;       // until the factory reset, or 0
    int access_seconds;      // that a phone can still get access, or 0
    int access_seconds_from; // the start of that countdown
} screen_moment_t;

/**
 * @brief Choose the most important message.
 *
 * @return The message, or SCREEN_MESSAGE_NONE to show the pages
 */
screen_message_t screen_message_choose(const screen_state_t* state, const screen_moment_t* moment);

/**
 * @brief Draw a message.
 *
 * @param[in] message The message
 * @param[in] state The state of the stick
 * @param[in] moment The things that only take a short time
 * @param[in] is_upright true for 80 x 160 pixels
 */
void screen_message_draw(
    screen_message_t message,
    const screen_state_t* state,
    const screen_moment_t* moment,
    bool is_upright
);

#endif // SCREEN_MESSAGE_H
