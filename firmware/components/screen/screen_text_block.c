#include "screen_text_block.h"

#include <stdbool.h>

#include "screen_letters.h"

/**
 * @brief The letters of one line.
 */
typedef struct line_s
{
    int start;
    int count;
} line_t;

typedef struct lines_s
{
    line_t items[SCREEN_TEXT_BLOCK_MAX_LINES];
    int count;
} lines_t;

/**
 * @brief The height of the capital letters and the distance between two lines, in pixels.
 */
typedef struct font_height_s
{
    int capital;
    int line;
} font_height_t;

static const font_height_t HEIGHTS[SCREEN_FONT_COUNT] = {
    [SCREEN_FONT_BOLD_44] = {31, 43},
    [SCREEN_FONT_BOLD_35] = {25, 34},
    [SCREEN_FONT_BOLD_30] = {21, 29},
    [SCREEN_FONT_BOLD_26] = {18, 25},
    [SCREEN_FONT_BOLD_22] = {15, 21},
    [SCREEN_FONT_BOLD_19] = {13, 18},
    [SCREEN_FONT_BOLD_17] = {12, 16},
    [SCREEN_FONT_BOLD_15] = {11, 14},
    [SCREEN_FONT_THIN_16] = {11, 15},
    [SCREEN_FONT_THIN_15] = {11, 14},
};

/**
 * @brief Check if a line can end after this letter.
 */
static bool is_good_end(uint16_t code)
{
    return code == ' ' || code == '-' || code == '_' || code == '.' || code == ':';
}

/**
 * @brief Find out how many letters go on the next line.
 */
static int get_line_count(screen_font_t font, const uint16_t* codes, int count, int width)
{
    int fit_count = count;
    while (fit_count > 1 && screen_letters_get_width(font, codes, fit_count) > width)
    {
        fit_count--;
    }

    if (fit_count == count)
    {
        return count;
    }

    // Prefer to end after a word, but not if that makes the line very short.
    for (int i = fit_count; i > fit_count * 45 / 100; i--)
    {
        if (is_good_end(codes[i - 1]))
        {
            return i;
        }
    }

    return fit_count;
}

/**
 * @brief Divide a text into lines.
 *
 * @return false if it needs too many lines
 */
static bool divide(
    const screen_letters_t* letters, const screen_text_size_t* size, int width, lines_t* lines
)
{
    lines->count = 0;
    int start = 0;

    while (start < letters->count)
    {
        if (lines->count == size->max_lines)
        {
            return false;
        }

        int count =
            get_line_count(size->font, &letters->codes[start], letters->count - start, width);
        lines->items[lines->count] = (line_t){.start = start, .count = count};
        lines->count++;
        start += count;
    }

    return true;
}

static void draw_lines(
    const screen_text_place_t* place,
    screen_font_t font,
    const screen_letters_t* letters,
    const lines_t* lines
)
{
    const font_height_t height = HEIGHTS[font];
    const int total_height = (lines->count - 1) * height.line + height.capital;
    int y = place->middle_y - total_height / 2 + height.capital;

    for (int i = 0; i < lines->count; i++)
    {
        const uint16_t* codes = &letters->codes[lines->items[i].start];
        int count = lines->items[i].count;
        while (count > 1 && codes[count - 1] == ' ')
        {
            count--; // a space at the end would move a line in the middle
        }

        screen_letters_draw(font, place->x, y, place->align, place->color, codes, count);
        y += height.line;
    }
}

void screen_text_block_draw(
    const screen_text_place_t* place,
    const screen_text_size_t* sizes,
    int size_count,
    const char* text
)
{
    screen_letters_t letters;
    screen_letters_read(text, &letters);
    lines_t lines;

    for (int i = 0; i < size_count; i++)
    {
        if (divide(&letters, &sizes[i], place->width, &lines))
        {
            draw_lines(place, sizes[i].font, &letters, &lines);
            return;
        }
    }

    const screen_text_size_t* smallest = &sizes[size_count - 1];
    screen_letters_t shorter = letters;

    for (int keep_count = letters.count - 1; keep_count > 0; keep_count--)
    {
        screen_letters_cut(&letters, keep_count, &shorter);
        if (divide(&shorter, smallest, place->width, &lines))
        {
            break;
        }
    }

    draw_lines(place, smallest->font, &shorter, &lines);
}
