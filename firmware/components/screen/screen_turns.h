#ifndef SCREEN_TURNS_H
#define SCREEN_TURNS_H

#include <stdint.h>

#include "screen_settings.h"
#include "screen_state.h"

/**
 * @brief The page that has its turn.
 */
typedef struct screen_turn_s
{
    screen_page_t page;
    int index;  // its place in the row of pages, from 0
    int count;  // all pages that take turns
    float part; // how much of its time is over, from 0.0 to 1.0
} screen_turn_t;

/**
 * @brief Find out which page to show now. Goes to the next page when the time is over.
 *
 * @param[in] state The state of the stick
 * @param[in] settings The time and the pages that the user chose
 * @param[in] time_ms The time now
 *
 * @return The page
 */
screen_turn_t screen_turns_get(
    const screen_state_t* state, const screen_settings_t* settings, int64_t time_ms
);

/**
 * @brief Start the time of the page again, because a message was on the screen.
 *
 * @param[in] time_ms The time now
 */
void screen_turns_wait(int64_t time_ms);

/**
 * @brief Draw the bar at the bottom, with a piece for every page. The current piece fills up.
 *
 * @param[in] turn The page that has its turn
 */
void screen_turns_draw_bar(const screen_turn_t* turn);

#endif // SCREEN_TURNS_H
