#include "screen_firmware.h"

#include <stdio.h>

#include "screen_canvas.h"
#include "screen_icon.h"
#include "screen_page_draw.h"
#include "screen_text.h"

#define NOTE_SIZE  8
#define BAR_HEIGHT 10

/**
 * @brief Draw the new version, with a short text below it.
 */
static void draw_version(
    const char* version, const char* note, screen_color_t color, bool is_upright
)
{
    screen_align_t align = is_upright ? SCREEN_ALIGN_CENTER : SCREEN_ALIGN_LEFT;
    screen_font_t version_font = is_upright ? SCREEN_FONT_BOLD_26 : SCREEN_FONT_BOLD_30;
    int x = is_upright ? 40 : 66;
    int y = is_upright ? 62 : 0;

    screen_canvas_clear(is_upright, color);
    screen_icon_draw(
        SCREEN_ICON_DOWNLOAD, is_upright ? 14 : 5, is_upright ? 6 : 10, SCREEN_COLOR_INK
    );
    screen_text_draw(SCREEN_FONT_BOLD_19, x, y + 19, align, SCREEN_COLOR_INK, "Firmware");
    screen_text_draw(version_font, x, y + 45, align, SCREEN_COLOR_INK, version);
    screen_text_draw(SCREEN_FONT_BOLD_17, x, y + 65, align, SCREEN_COLOR_INK, note);
}

void screen_firmware_draw_loading(const screen_state_t* state, bool is_upright)
{
    char note[NOTE_SIZE];
    snprintf(note, sizeof(note), "%d%%", state->firmware_percent);
    draw_version(state->firmware_version, note, SCREEN_COLOR_ORANGE, is_upright);

    const int width = screen_canvas_get_width();
    const int y = screen_canvas_get_height() - BAR_HEIGHT;
    int done_width = width * state->firmware_percent / 100;
    screen_canvas_fill(0, y, width, BAR_HEIGHT, SCREEN_COLOR_DARK_ORANGE);
    screen_canvas_fill(0, y, done_width, BAR_HEIGHT, SCREEN_COLOR_INK);
}

void screen_firmware_draw_waiting(const screen_state_t* state, bool is_upright)
{
    draw_version(state->firmware_version, "Waiting", SCREEN_COLOR_GREEN, is_upright);
}

void screen_firmware_draw_busy(const screen_state_t* state, bool is_upright)
{
    draw_version(state->firmware_version, "Don't unplug", SCREEN_COLOR_ORANGE, is_upright);
}

void screen_page_draw_firmware(const screen_state_t* state)
{
    draw_version(
        state->firmware_version, "Available", SCREEN_COLOR_PURPLE, screen_canvas_is_upright()
    );
}
