// Why there are changes that are not on the stick yet.
#include <string.h>

#include "screen_canvas.h"
#include "screen_firmware.h"
#include "screen_icon.h"
#include "screen_page_draw.h"
#include "screen_text.h"
#include "screen_text_block.h"

static const screen_text_size_t TEXT_SIZES[] = {
    {SCREEN_FONT_BOLD_30, 2},
    {SCREEN_FONT_BOLD_26, 2},
    {SCREEN_FONT_BOLD_22, 2},
};

/**
 * @brief Changes are ready, but the machine is using the drive.
 */
static void draw_waiting(void)
{
    bool is_upright = screen_canvas_is_upright();
    screen_canvas_clear(is_upright, SCREEN_COLOR_GREEN);
    screen_icon_draw(
        SCREEN_ICON_DOWNLOAD, is_upright ? 14 : 14, is_upright ? 18 : 12, SCREEN_COLOR_INK
    );
    screen_icon_draw(
        SCREEN_ICON_HOURGLASS, is_upright ? 14 : 94, is_upright ? 86 : 12, SCREEN_COLOR_INK
    );
}

/**
 * @brief The stick and the server have different files with the same name.
 */
static void draw_conflict(const char* path)
{
    bool is_upright = screen_canvas_is_upright();
    int width = is_upright ? 80 : 70;
    int middle = width / 2;
    screen_canvas_fill(0, 0, width, is_upright ? 80 : 76, SCREEN_COLOR_ORANGE);

    screen_icon_draw(SCREEN_ICON_FILE, middle - 39, 20, SCREEN_COLOR_INK);
    screen_icon_draw(SCREEN_ICON_FILE, middle + 3, 20, SCREEN_COLOR_INK);
    screen_text_draw(SCREEN_FONT_BOLD_30, middle, 48, SCREEN_ALIGN_CENTER, SCREEN_COLOR_INK, "?");

    const char* slash = strrchr(path, '/');
    const char* name = slash != NULL ? slash + 1 : path;
    int x = is_upright ? 40 : 77;
    int y = is_upright ? 82 : 0;
    screen_align_t align = is_upright ? SCREEN_ALIGN_CENTER : SCREEN_ALIGN_LEFT;

    screen_text_draw_short(
        SCREEN_FONT_BOLD_19, x, y + 21, align, SCREEN_COLOR_TEXT, is_upright ? 78 : 81, name
    );
    screen_text_draw(SCREEN_FONT_THIN_16, x, y + 46, align, SCREEN_COLOR_TEXT, "Filename");
    screen_text_draw(SCREEN_FONT_THIN_16, x, y + 62, align, SCREEN_COLOR_TEXT, "conflict");
}

static void draw_failed(const char* reason)
{
    bool is_upright = screen_canvas_is_upright();
    screen_canvas_clear(is_upright, SCREEN_COLOR_ORANGE);
    screen_icon_draw(SCREEN_ICON_DOWNLOAD, is_upright ? 14 : 10, 12, SCREEN_COLOR_INK);
    screen_icon_draw_cross(is_upright ? 62 : 60, 56, SCREEN_COLOR_INK, SCREEN_COLOR_ORANGE);

    const screen_text_place_t place = {
        is_upright ? 40 : 117,
        is_upright ? 118 : 38,
        is_upright ? 78 : 82,
        SCREEN_ALIGN_CENTER,
        SCREEN_COLOR_INK,
    };
    screen_text_block_draw(&place, TEXT_SIZES, SCREEN_TEXT_SIZE_COUNT(TEXT_SIZES), reason);
}

void screen_page_draw_problem(const screen_state_t* state)
{
    if (state->sync == SYNC_STATE_WAITING)
    {
        draw_waiting();
    }
    else if (state->sync != SYNC_STATE_FAILED)
    {
        screen_firmware_draw_waiting(state, screen_canvas_is_upright());
    }
    else if (state->is_drive_full)
    {
        draw_failed("Drive full");
    }
    else if (state->conflict[0] != '\0')
    {
        draw_conflict(state->conflict);
    }
    else
    {
        draw_failed("Update failed");
    }
}
