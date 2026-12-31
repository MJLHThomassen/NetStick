#ifndef SCREEN_PAGE_H
#define SCREEN_PAGE_H

#include <stdbool.h>

#include "screen_settings.h"
#include "screen_state.h"

// The pages that take turns. screen_page_t is in screen_settings.h.

// The height at the bottom that a page leaves free for the time bar.
#define SCREEN_PAGE_BAR_ROOM 4

/**
 * @brief Check if a page has something to show now.
 *
 * @param[in] page The page
 * @param[in] state The state of the stick
 *
 * @return true if it can take a turn
 */
bool screen_page_is_useful(screen_page_t page, const screen_state_t* state);

/**
 * @brief Draw a page.
 *
 * @param[in] page The page
 * @param[in] state The state of the stick
 * @param[in] is_upright true for 80 x 160 pixels
 */
void screen_page_draw(screen_page_t page, const screen_state_t* state, bool is_upright);

#endif // SCREEN_PAGE_H
