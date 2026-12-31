// For boards without a screen.
#include "screen.h"

void screen_start(void)
{
}

bool screen_is_available(void)
{
    return false;
}

void screen_set_reset_countdown(int seconds_left)
{
    (void)seconds_left;
}

bool screen_draw_preview(screen_page_t page, bool is_upright, uint16_t* pixels)
{
    (void)page;
    (void)is_upright;
    (void)pixels;
    return false;
}

void screen_show_access(int seconds)
{
    (void)seconds;
}
