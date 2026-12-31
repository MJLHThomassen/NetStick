#include "screen_settings.h"

#include <inttypes.h>
#include <stdio.h>

#include "settings.h"

// The settings are saved as three numbers: the turn, the seconds and the hidden pages.
#define FORMAT_READ "%d %d %" SCNx32
#define FORMAT_SAVE "%d %d %" PRIx32

static const screen_settings_t NORMAL = {.turn = 0, .seconds = 5, .hidden_pages = 0};

bool screen_settings_is_valid(const screen_settings_t* settings)
{
    bool is_turn_valid = settings->turn >= 0 && settings->turn < 360 && settings->turn % 90 == 0;
    return is_turn_valid && settings->seconds >= SCREEN_SETTINGS_MIN_SECONDS &&
           settings->seconds <= SCREEN_SETTINGS_MAX_SECONDS;
}

screen_settings_t screen_settings_read(void)
{
    char text[SETTINGS_SCREEN_SIZE];
    screen_settings_t saved;

    if (!settings_read(SETTINGS_KEY_SCREEN, text, sizeof(text)) ||
        sscanf(text, FORMAT_READ, &saved.turn, &saved.seconds, &saved.hidden_pages) != 3 ||
        !screen_settings_is_valid(&saved))
    {
        return NORMAL;
    }

    return saved;
}

bool screen_settings_save(const screen_settings_t* settings)
{
    if (!screen_settings_is_valid(settings))
    {
        return false;
    }

    char text[SETTINGS_SCREEN_SIZE];
    snprintf(
        text, sizeof(text), FORMAT_SAVE, settings->turn, settings->seconds, settings->hidden_pages
    );
    return settings_save(SETTINGS_KEY_SCREEN, text);
}

bool screen_settings_has_page(const screen_settings_t* settings, screen_page_t page)
{
    return (settings->hidden_pages & (1U << page)) == 0;
}
