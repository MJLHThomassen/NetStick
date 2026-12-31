#include "screen_turns.h"

#include <math.h>
#include <stdbool.h>

#include "screen_canvas.h"
#include "screen_page.h"

#define BAR_HEIGHT 3
#define BAR_GAP    3

static screen_page_t s_page = SCREEN_PAGE_LINKS;
static int64_t s_started_ms;
static bool s_had_problem;

static bool is_visible(
    screen_page_t page, const screen_state_t* state, const screen_settings_t* settings
)
{
    return screen_settings_has_page(settings, page) && screen_page_is_useful(page, state);
}

/**
 * @brief Find the next page to show. After the last page comes the first one.
 *
 * @return The next page, or the same one if there is no other
 */
static screen_page_t get_next(const screen_state_t* state, const screen_settings_t* settings)
{
    for (int i = 1; i <= SCREEN_PAGE_COUNT; i++)
    {
        screen_page_t page = (s_page + i) % SCREEN_PAGE_COUNT;
        if (is_visible(page, state, settings))
        {
            return page;
        }
    }

    return SCREEN_PAGE_LINKS; // the user turned everything off
}

static void go_to(screen_page_t page, int64_t time_ms)
{
    s_page = page;
    s_started_ms = time_ms;
}

/**
 * @brief Count the pages that take turns, and find the place of the current one.
 */
static void count_pages(
    const screen_state_t* state, const screen_settings_t* settings, screen_turn_t* turn
)
{
    turn->index = 0;
    turn->count = 0;

    for (screen_page_t page = 0; page < SCREEN_PAGE_COUNT; page++)
    {
        if (page == s_page)
        {
            turn->index = turn->count;
        }
        if (page == s_page || is_visible(page, state, settings))
        {
            turn->count++;
        }
    }
}

screen_turn_t screen_turns_get(
    const screen_state_t* state, const screen_settings_t* settings, int64_t time_ms
)
{
    const int64_t duration_ms = settings->seconds * 1000LL;

    // Show a new problem right away.
    bool has_problem = screen_state_has_problem(state);
    if (has_problem && !s_had_problem)
    {
        go_to(SCREEN_PAGE_PROBLEM, time_ms);
    }
    s_had_problem = has_problem;

    if (time_ms - s_started_ms >= duration_ms || !is_visible(s_page, state, settings))
    {
        go_to(get_next(state, settings), time_ms);
    }

    screen_turn_t turn = {
        .page = s_page,
        .part = (float)(time_ms - s_started_ms) / (float)duration_ms,
    };
    count_pages(state, settings, &turn);
    return turn;
}

void screen_turns_wait(int64_t time_ms)
{
    s_started_ms = time_ms;
}

void screen_turns_draw_bar(const screen_turn_t* turn)
{
    const int width = screen_canvas_get_width();
    const int y = screen_canvas_get_height() - BAR_HEIGHT;

    for (int i = 0; i < turn->count; i++)
    {
        int left = (width + BAR_GAP) * i / turn->count;
        int right = (width + BAR_GAP) * (i + 1) / turn->count - BAR_GAP;
        screen_color_t color = i < turn->index ? SCREEN_COLOR_WHITE : SCREEN_COLOR_OFF;
        screen_canvas_fill(left, y, right - left, BAR_HEIGHT, color);

        if (i == turn->index)
        {
            int filled = (int)lroundf((float)(right - left) * turn->part);
            screen_canvas_fill(left, y, filled, BAR_HEIGHT, SCREEN_COLOR_WHITE);
        }
    }
}
