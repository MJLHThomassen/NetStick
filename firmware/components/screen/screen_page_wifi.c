#include <stdio.h>

#include "screen_canvas.h"
#include "screen_icon.h"
#include "screen_page_draw.h"
#include "screen_qr.h"
#include "screen_signal.h"
#include "screen_text.h"
#include "screen_text_block.h"

#define ADDRESS_SIZE 48
#define QR_TEXT_SIZE 64
#define ALL_ARCS     3

static const screen_text_size_t NAME_SIZES[] = {
    {SCREEN_FONT_BOLD_26, 1},
    {SCREEN_FONT_BOLD_22, 1},
    {SCREEN_FONT_BOLD_19, 1},
    {SCREEN_FONT_BOLD_17, 1},
    {SCREEN_FONT_BOLD_15, 2},
};

static const screen_text_size_t UPRIGHT_NAME_SIZES[] = {
    {SCREEN_FONT_BOLD_26, 1},
    {SCREEN_FONT_BOLD_22, 1},
    {SCREEN_FONT_BOLD_19, 2},
    {SCREEN_FONT_BOLD_17, 2},
    {SCREEN_FONT_BOLD_15, 3},
};

static const screen_text_size_t PROBLEM_SIZES[] = {
    {SCREEN_FONT_THIN_16, 2},
    {SCREEN_FONT_THIN_15, 2},
};

/**
 * @brief Get a short text for the problem.
 */
static const char* get_problem_text(const screen_state_t* state)
{
    if (state->network == NETWORK_STATE_CONNECTING)
    {
        return "Connecting";
    }

    switch (state->network_problem)
    {
        case NETWORK_PROBLEM_PASSWORD:
            return "Wrong password?";
        case NETWORK_PROBLEM_NOT_FOUND:
            return "Not found";
        case NETWORK_PROBLEM_SECURITY:
            return "Use WPA2 or WPA3";
        default:
            return "Can't connect";
    }
}

static screen_color_t get_color(const screen_state_t* state)
{
    switch (state->network)
    {
        case NETWORK_STATE_ONLINE:
            return SCREEN_COLOR_BLUE;
        case NETWORK_STATE_CONNECTING:
            return SCREEN_COLOR_ORANGE;
        default:
            return SCREEN_COLOR_RED;
    }
}

/**
 * @brief Get how many arcs of the Wi-Fi icon are dark. More arcs is a better signal.
 */
static int get_arcs(const screen_state_t* state)
{
    return state->network == NETWORK_STATE_ONLINE ? screen_signal_get_arcs(state->signal_dbm)
                                                  : ALL_ARCS;
}

static void draw_wide(const screen_state_t* state, screen_color_t color, const char* signal)
{
    screen_canvas_fill(0, 0, 160, 36, color);
    screen_icon_draw_small_wifi(5, 1, get_arcs(state), SCREEN_COLOR_INK, SCREEN_COLOR_DARK_BLUE);

    const screen_text_place_t name = {80, 48, 154, SCREEN_ALIGN_CENTER, SCREEN_COLOR_TEXT};
    screen_text_block_draw(&name, NAME_SIZES, SCREEN_TEXT_SIZE_COUNT(NAME_SIZES), state->wifi_name);

    if (state->network != NETWORK_STATE_ONLINE)
    {
        screen_icon_draw_small_cross(38, 26, SCREEN_COLOR_INK, color);
        screen_text_draw(
            SCREEN_FONT_BOLD_22, 154, 26, SCREEN_ALIGN_RIGHT, SCREEN_COLOR_INK, "No Wi-Fi"
        );
        screen_text_draw(
            SCREEN_FONT_THIN_16,
            80,
            73,
            SCREEN_ALIGN_CENTER,
            SCREEN_COLOR_GREY,
            get_problem_text(state)
        );
        return;
    }

    char address[ADDRESS_SIZE];
    snprintf(address, sizeof(address), "%s.local", state->hostname);
    screen_text_draw(SCREEN_FONT_BOLD_22, 154, 18, SCREEN_ALIGN_RIGHT, SCREEN_COLOR_INK, signal);
    screen_text_draw(SCREEN_FONT_THIN_15, 154, 32, SCREEN_ALIGN_RIGHT, SCREEN_COLOR_INK, state->ip);
    screen_text_draw_short(
        SCREEN_FONT_THIN_16, 80, 73, SCREEN_ALIGN_CENTER, SCREEN_COLOR_GREY, 154, address
    );
}

static void draw_upright(const screen_state_t* state, screen_color_t color, const char* signal)
{
    screen_canvas_fill(0, 0, 80, 80, color);
    screen_icon_draw_wifi(18, -2, get_arcs(state), SCREEN_COLOR_INK, SCREEN_COLOR_DARK_BLUE);

    const screen_text_place_t name = {40, 104, 78, SCREEN_ALIGN_CENTER, SCREEN_COLOR_TEXT};
    screen_text_block_draw(
        &name, UPRIGHT_NAME_SIZES, SCREEN_TEXT_SIZE_COUNT(UPRIGHT_NAME_SIZES), state->wifi_name
    );

    if (state->network != NETWORK_STATE_ONLINE)
    {
        screen_icon_draw_cross(58, 34, SCREEN_COLOR_INK, color);
        screen_text_draw(
            SCREEN_FONT_BOLD_22, 40, 70, SCREEN_ALIGN_CENTER, SCREEN_COLOR_INK, "No Wi-Fi"
        );
        const screen_text_place_t problem = {40, 138, 78, SCREEN_ALIGN_CENTER, SCREEN_COLOR_GREY};
        screen_text_block_draw(
            &problem, PROBLEM_SIZES, SCREEN_TEXT_SIZE_COUNT(PROBLEM_SIZES), get_problem_text(state)
        );
        return;
    }

    screen_text_draw(SCREEN_FONT_BOLD_22, 40, 58, SCREEN_ALIGN_CENTER, SCREEN_COLOR_INK, signal);
    screen_text_draw(SCREEN_FONT_THIN_15, 40, 74, SCREEN_ALIGN_CENTER, SCREEN_COLOR_INK, state->ip);
    screen_text_draw_short(
        SCREEN_FONT_THIN_15, 40, 139, SCREEN_ALIGN_CENTER, SCREEN_COLOR_GREY, 78, state->hostname
    );
    screen_text_draw(
        SCREEN_FONT_THIN_15, 40, 151, SCREEN_ALIGN_CENTER, SCREEN_COLOR_GREY, ".local"
    );
}

void screen_page_draw_wifi(const screen_state_t* state)
{
    char signal[16];
    snprintf(signal, sizeof(signal), "%d dBm", state->signal_dbm);

    if (screen_canvas_is_upright())
    {
        draw_upright(state, get_color(state), signal);
    }
    else
    {
        draw_wide(state, get_color(state), signal);
    }
}

void screen_page_draw_setup(const screen_state_t* state)
{
    char text[QR_TEXT_SIZE];
    snprintf(text, sizeof(text), "WIFI:T:nopass;S:%s;;", state->setup_name);

    // The code is at the top left. The rest is red, because the stick has no Wi-Fi.
    screen_canvas_clear(screen_canvas_is_upright(), SCREEN_COLOR_RED);
    screen_qr_draw(text, SCREEN_QR_SMALL);

    bool is_upright = screen_canvas_is_upright();
    int x = is_upright ? 0 : 77;
    int y = is_upright ? 88 : 8;
    screen_icon_draw(SCREEN_ICON_PHONE, x, y + 2, SCREEN_COLOR_INK);
    screen_icon_draw_wifi(x + 34, y - 2, 3, SCREEN_COLOR_INK, SCREEN_COLOR_INK);
    screen_icon_draw_small_cross(x + 72, y + 34, SCREEN_COLOR_INK, SCREEN_COLOR_RED);
    screen_text_draw(
        SCREEN_FONT_THIN_15,
        is_upright ? 40 : 118,
        is_upright ? 146 : 69,
        SCREEN_ALIGN_CENTER,
        SCREEN_COLOR_INK,
        state->setup_name
    );
}
