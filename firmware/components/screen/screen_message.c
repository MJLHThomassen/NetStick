#include "screen_message.h"

#include <stdio.h>

#include "screen_canvas.h"
#include "screen_firmware.h"
#include "screen_icon.h"
#include "screen_message_update.h"
#include "screen_qr.h"
#include "screen_setup.h"
#include "screen_text.h"
#include "screen_text_block.h"

#define ARC_TIME_MS  400 // for each arc of the Wi-Fi icon
#define RESET_FROM_S 5
#define QR_TEXT_SIZE 64

static const screen_text_size_t NAME_SIZES[] = {
    {SCREEN_FONT_BOLD_19, 1},
    {SCREEN_FONT_BOLD_17, 1},
    {SCREEN_FONT_BOLD_15, 1},
};

static const screen_text_size_t QUESTION_SIZES[] = {
    {SCREEN_FONT_BOLD_30, 1},
    {SCREEN_FONT_BOLD_26, 1},
};

screen_message_t screen_message_choose(const screen_state_t* state, const screen_moment_t* moment)
{
    if (moment->reset_seconds > 0)
    {
        return SCREEN_MESSAGE_RESET;
    }

    if (!state->is_drive_ok)
    {
        return SCREEN_MESSAGE_BAD_DRIVE;
    }

    if (state->is_firmware_busy)
    {
        return SCREEN_MESSAGE_FIRMWARE_BUSY;
    }

    if (state->is_drive_taken)
    {
        return SCREEN_MESSAGE_UPDATING;
    }

    if (moment->access_seconds > 0 && state->ip[0] != '\0')
    {
        return SCREEN_MESSAGE_ACCESS;
    }

    if (state->is_firmware_loading)
    {
        return SCREEN_MESSAGE_FIRMWARE_LOADING;
    }

    if (moment->is_just_updated)
    {
        return SCREEN_MESSAGE_UPDATED;
    }

    if (!state->has_wifi)
    {
        return SCREEN_MESSAGE_SETUP;
    }

    bool is_joining = state->network == NETWORK_STATE_CONNECTING && !state->was_online;
    return is_joining ? SCREEN_MESSAGE_JOINING : SCREEN_MESSAGE_NONE;
}

static void draw_logo(bool is_upright)
{
    screen_canvas_clear(is_upright, SCREEN_COLOR_BACKGROUND);
    screen_icon_draw(SCREEN_ICON_LOGO, is_upright ? 5 : 45, is_upright ? 42 : 2, SCREEN_COLOR_BLUE);
}

static void draw_reset(int seconds, bool is_upright)
{
    char text[8];
    snprintf(text, sizeof(text), "%d", seconds);

    screen_canvas_clear(is_upright, SCREEN_COLOR_TEXT);
    float part = (float)seconds / RESET_FROM_S;
    screen_icon_draw_ring(40, 40, part, SCREEN_COLOR_INK, SCREEN_COLOR_DARK_WHITE);
    screen_text_draw(SCREEN_FONT_BOLD_44, 40, 55, SCREEN_ALIGN_CENTER, SCREEN_COLOR_INK, text);

    screen_icon_draw(
        SCREEN_ICON_FACTORY_RESET, is_upright ? 40 : 119, is_upright ? 112 : 30, SCREEN_COLOR_INK
    );
    screen_text_draw(
        SCREEN_FONT_BOLD_15,
        is_upright ? 40 : 119,
        is_upright ? 152 : 71,
        SCREEN_ALIGN_CENTER,
        SCREEN_COLOR_INK,
        "Factory reset?"
    );
}

static void draw_bad_drive(bool is_upright)
{
    int x = is_upright ? 18 : 14;
    int y = is_upright ? 20 : 9;
    screen_canvas_clear(is_upright, SCREEN_COLOR_RED);
    screen_icon_draw(SCREEN_ICON_SD_CARD, x, y, SCREEN_COLOR_INK);
    screen_icon_draw(SCREEN_ICON_WARNING, x + 2, y + 16, SCREEN_COLOR_RED);

    const screen_text_place_t place = {
        is_upright ? 40 : 110,
        is_upright ? 115 : 40,
        is_upright ? 78 : 92,
        SCREEN_ALIGN_CENTER,
        SCREEN_COLOR_INK,
    };
    screen_text_block_draw(
        &place, QUESTION_SIZES, SCREEN_TEXT_SIZE_COUNT(QUESTION_SIZES), "FAT32?"
    );
}

/**
 * @brief Draw a QR code with the address of the stick, and a countdown.
 */
static void draw_access(const char* ip, const screen_moment_t* moment, bool is_upright)
{
    char address[QR_TEXT_SIZE];
    char seconds[8];
    snprintf(address, sizeof(address), "HTTP://%s", ip);
    snprintf(seconds, sizeof(seconds), "%d", moment->access_seconds);

    screen_canvas_clear(is_upright, SCREEN_COLOR_BACKGROUND);
    screen_qr_draw(address, SCREEN_QR_LARGE);

    int x = is_upright ? 40 : 120;
    int y = is_upright ? 120 : 40;
    float part = (float)moment->access_seconds / (float)moment->access_seconds_from;
    screen_icon_draw_ring(x, y, part, SCREEN_COLOR_BLUE, SCREEN_COLOR_OFF);
    screen_text_draw(
        SCREEN_FONT_BOLD_30, x, y + 11, SCREEN_ALIGN_CENTER, SCREEN_COLOR_TEXT, seconds
    );
}

static void draw_joining(const char* wifi_name, int64_t time_ms, bool is_upright)
{
    int arcs = (int)(time_ms / ARC_TIME_MS % 4);
    screen_canvas_clear(is_upright, SCREEN_COLOR_BLUE);
    screen_icon_draw_large_wifi(
        is_upright ? 8 : 48, is_upright ? 36 : -2, arcs, SCREEN_COLOR_INK, SCREEN_COLOR_DARK_BLUE
    );

    const screen_text_place_t place = {
        is_upright ? 40 : 80,
        is_upright ? 118 : 69,
        is_upright ? 78 : 154,
        SCREEN_ALIGN_CENTER,
        SCREEN_COLOR_INK,
    };
    screen_text_block_draw(&place, NAME_SIZES, SCREEN_TEXT_SIZE_COUNT(NAME_SIZES), wifi_name);
}

/**
 * @brief Draw a QR code that connects a phone to the setup network, and then one that opens the
 *        setup page. Not every phone opens that page by itself.
 */
static void draw_setup(const screen_state_t* state, bool is_upright)
{
    screen_canvas_clear(is_upright, SCREEN_COLOR_BLUE);
    screen_setup_draw_qr(state, SCREEN_QR_LARGE);

    int x = is_upright ? 1 : 80;
    int y = is_upright ? 90 : 10;
    if (state->has_phone)
    {
        screen_icon_draw(SCREEN_ICON_PHONE, x + 20, y + 2, SCREEN_COLOR_INK);
    }
    else
    {
        screen_icon_draw(SCREEN_ICON_PHONE, x, y + 2, SCREEN_COLOR_INK);
        screen_icon_draw_wifi(x + 32, y - 1, 3, SCREEN_COLOR_INK, SCREEN_COLOR_INK);
    }

    screen_text_draw(
        SCREEN_FONT_THIN_15,
        x + 39,
        y + 61,
        SCREEN_ALIGN_CENTER,
        SCREEN_COLOR_INK,
        screen_setup_get_text(state)
    );
}

void screen_message_draw(
    screen_message_t message,
    const screen_state_t* state,
    const screen_moment_t* moment,
    bool is_upright
)
{
    switch (message)
    {
        case SCREEN_MESSAGE_NONE:
            break;
        case SCREEN_MESSAGE_LOGO:
            draw_logo(is_upright);
            break;
        case SCREEN_MESSAGE_RESET:
            draw_reset(moment->reset_seconds, is_upright);
            break;
        case SCREEN_MESSAGE_BAD_DRIVE:
            draw_bad_drive(is_upright);
            break;
        case SCREEN_MESSAGE_FIRMWARE_BUSY:
            screen_firmware_draw_busy(state, is_upright);
            break;
        case SCREEN_MESSAGE_FIRMWARE_LOADING:
            screen_firmware_draw_loading(state, is_upright);
            break;
        case SCREEN_MESSAGE_UPDATING:
            screen_message_update_draw_busy(state, is_upright);
            break;
        case SCREEN_MESSAGE_UPDATED:
            screen_message_update_draw_done(state, is_upright);
            break;
        case SCREEN_MESSAGE_ACCESS:
            draw_access(state->ip, moment, is_upright);
            break;
        case SCREEN_MESSAGE_JOINING:
            draw_joining(state->wifi_name, moment->time_ms, is_upright);
            break;
        case SCREEN_MESSAGE_SETUP:
            draw_setup(state, is_upright);
            break;
    }
}
