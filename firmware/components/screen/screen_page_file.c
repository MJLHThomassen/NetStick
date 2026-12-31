#include <ctype.h>
#include <string.h>

#include "screen_canvas.h"
#include "screen_file_type.h"
#include "screen_icon.h"
#include "screen_page_draw.h"
#include "screen_text.h"
#include "screen_text_block.h"

#define EXTENSION_SIZE 6 // longer ones are not useful to show

static const screen_text_size_t NAME_SIZES[] = {
    {SCREEN_FONT_BOLD_26, 1},
    {SCREEN_FONT_BOLD_22, 1},
    {SCREEN_FONT_BOLD_19, 2},
    {SCREEN_FONT_BOLD_17, 2},
};

/**
 * @brief Split "Tulip.pes" into "Tulip" and "PES".
 *
 * @param[in,out] name The name. Loses its extension.
 * @param[out] extension Gets the extension in capitals, or "" if there is none
 */
static void split_name(char* name, char extension[EXTENSION_SIZE])
{
    extension[0] = '\0';

    char* dot = strrchr(name, '.');
    if (dot == NULL || dot == name || strlen(dot + 1) >= EXTENSION_SIZE)
    {
        return;
    }

    for (int i = 0; i < EXTENSION_SIZE; i++)
    {
        extension[i] = (char)toupper((unsigned char)dot[1 + i]);
        if (extension[i] == '\0')
        {
            break;
        }
    }
    *dot = '\0';
}

/**
 * @brief Draw the icon of the file, with its extension in the corner.
 */
static void draw_picture(const char* extension, int width, int height)
{
    screen_file_type_t type = screen_file_type_find(extension);
    screen_canvas_fill(0, 0, width, height, type.color);
    screen_icon_draw(type.icon, width / 2 - 23, height / 2 - 32, SCREEN_COLOR_INK);

    if (extension[0] != '\0')
    {
        int label_width = screen_text_get_width(SCREEN_FONT_BOLD_17, extension) + 10;
        screen_canvas_fill(0, height - 18, label_width, 18, SCREEN_COLOR_INK);
        screen_text_draw(
            SCREEN_FONT_BOLD_17, 5, height - 3, SCREEN_ALIGN_LEFT, SCREEN_COLOR_WHITE, extension
        );
    }
}

void screen_page_draw_file(const screen_state_t* state)
{
    bool is_upright = screen_canvas_is_upright();
    const screen_files_t* files = &state->files;

    char name[SCREEN_FILES_TEXT_SIZE];
    char extension[EXTENSION_SIZE];
    strlcpy(name, files->name, sizeof(name));
    split_name(name, extension);
    draw_picture(extension, is_upright ? 80 : 70, is_upright ? 80 : 76);

    int x = is_upright ? 40 : 77;
    int width = is_upright ? 78 : 81;
    screen_align_t align = is_upright ? SCREEN_ALIGN_CENTER : SCREEN_ALIGN_LEFT;

    // Without a date there is more room for the name.
    bool has_date = files->date[0] != '\0';
    int middle_y = is_upright ? 98 : 20;
    const screen_text_place_t place = {
        x, has_date ? middle_y : middle_y + 8, width, align, SCREEN_COLOR_TEXT
    };
    screen_text_block_draw(&place, NAME_SIZES, SCREEN_TEXT_SIZE_COUNT(NAME_SIZES), name);
    screen_text_draw(
        SCREEN_FONT_THIN_15, x, is_upright ? 131 : 54, align, SCREEN_COLOR_TEXT, files->date
    );

    if (files->folder[0] != '\0')
    {
        int folder_x = is_upright ? 5 : 76;
        int folder_y = is_upright ? 135 : 57;
        screen_icon_draw(SCREEN_ICON_SMALL_FOLDER, folder_x, folder_y, SCREEN_COLOR_GREY);
        screen_text_draw_short(
            SCREEN_FONT_THIN_15,
            folder_x + 19,
            folder_y + 14,
            SCREEN_ALIGN_LEFT,
            SCREEN_COLOR_GREY,
            is_upright ? 54 : 63,
            files->folder
        );
    }
}
