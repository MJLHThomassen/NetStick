#include "screen_letters.h"

#include <stdbool.h>
#include <string.h>

#include "screen_mask.h"

#define TABLE_COUNT SCREEN_FONT_COUNT // every font is a table
#define UNITS       64                // the widths in the file are in 1/64 pixel

#define SPACE   ' '
#define UNKNOWN '?'    // for letters that are not in the font
#define DOTS    0x2026 // "…"

extern const uint8_t s_file[] asm("_binary_fonts_bin_start");

// ---- Find a letter in the file

static uint16_t get_letter_count(screen_font_t font)
{
    uint16_t count;
    memcpy(&count, &s_file[font * sizeof(count)], sizeof(count));
    return count;
}

/**
 * @brief Find a letter. The letters of a font are sorted, so look in the middle and then in the
 *        half that has it.
 *
 * @return false if the font doesn't have it
 */
static bool find_letter(screen_font_t font, uint16_t code, screen_mask_t* mask)
{
    size_t first = 0;
    for (int i = 0; i < (int)font; i++)
    {
        first += get_letter_count(i);
    }

    size_t end = first + get_letter_count(font);
    while (first < end)
    {
        size_t middle = (first + end) / 2;
        *mask = screen_mask_read(s_file, TABLE_COUNT, middle);

        if (mask->code == code)
        {
            return true;
        }

        if (mask->code < code)
        {
            first = middle + 1;
        }
        else
        {
            end = middle;
        }
    }

    return false;
}

static screen_mask_t get_letter(screen_font_t font, uint16_t code)
{
    screen_mask_t mask = {0};

    if (!find_letter(font, code, &mask))
    {
        find_letter(font, UNKNOWN, &mask);
    }

    return mask;
}

// ---- Read UTF-8

/**
 * @brief Read one letter of a text.
 *
 * In UTF-8, the first byte of a letter says how many bytes follow. Those start with the bits 10.
 *
 * @param[in,out] text Moves to the next letter
 *
 * @return The number of the letter in Unicode, or UNKNOWN if it needs more than 16 bits
 */
static uint16_t read_letter(const char** text)
{
    const uint8_t first = (uint8_t)**text;
    (*text)++;

    uint32_t code = first;
    if (first >= 0xF0)
    {
        code = first & 0x07;
    }
    else if (first >= 0xE0)
    {
        code = first & 0x0F;
    }
    else if (first >= 0xC0)
    {
        code = first & 0x1F;
    }

    while (((uint8_t)**text & 0xC0) == 0x80)
    {
        code = code << 6 | ((uint8_t)**text & 0x3F);
        (*text)++;
    }

    return code <= UINT16_MAX ? (uint16_t)code : UNKNOWN;
}

void screen_letters_read(const char* text, screen_letters_t* letters)
{
    letters->count = 0;

    while (*text != '\0' && letters->count < SCREEN_LETTERS_MAX)
    {
        letters->codes[letters->count] = read_letter(&text);
        letters->count++;
    }
}

// ---- Measure and draw

int screen_letters_get_width(screen_font_t font, const uint16_t* codes, int count)
{
    int width = 0;

    for (int i = 0; i < count; i++)
    {
        width += get_letter(font, codes[i]).advance;
    }

    return (width + UNITS - 1) / UNITS;
}

void screen_letters_draw(
    screen_font_t font,
    int x,
    int y,
    screen_align_t align,
    screen_color_t color,
    const uint16_t* codes,
    int count
)
{
    if (align == SCREEN_ALIGN_CENTER)
    {
        x -= screen_letters_get_width(font, codes, count) / 2;
    }
    else if (align == SCREEN_ALIGN_RIGHT)
    {
        x -= screen_letters_get_width(font, codes, count);
    }

    int position = x * UNITS;
    for (int i = 0; i < count; i++)
    {
        screen_mask_t letter = get_letter(font, codes[i]);
        screen_mask_draw(s_file, &letter, (position + UNITS / 2) / UNITS, y, 0, color);
        position += letter.advance;
    }
}

void screen_letters_cut(const screen_letters_t* letters, int keep_count, screen_letters_t* result)
{
    int start_count = (keep_count + 1) / 2;
    int end_index = letters->count - (keep_count - start_count);

    // Don't leave a space next to the dots.
    while (start_count > 0 && letters->codes[start_count - 1] == SPACE)
    {
        start_count--;
    }
    while (end_index < letters->count && letters->codes[end_index] == SPACE)
    {
        end_index++;
    }

    const int end_count = letters->count - end_index;
    memcpy(result->codes, letters->codes, start_count * sizeof(uint16_t));
    result->codes[start_count] = DOTS;
    memcpy(
        &result->codes[start_count + 1], &letters->codes[end_index], end_count * sizeof(uint16_t)
    );
    result->count = start_count + 1 + end_count;
}
