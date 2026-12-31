#include "screen_text.h"

#include "screen_letters.h"

int screen_text_get_width(screen_font_t font, const char* text)
{
    screen_letters_t letters;
    screen_letters_read(text, &letters);
    return screen_letters_get_width(font, letters.codes, letters.count);
}

void screen_text_draw(
    screen_font_t font, int x, int y, screen_align_t align, screen_color_t color, const char* text
)
{
    screen_letters_t letters;
    screen_letters_read(text, &letters);
    screen_letters_draw(font, x, y, align, color, letters.codes, letters.count);
}

void screen_text_draw_short(
    screen_font_t font,
    int x,
    int y,
    screen_align_t align,
    screen_color_t color,
    int max_width,
    const char* text
)
{
    screen_letters_t letters;
    screen_letters_read(text, &letters);

    screen_letters_t shorter = letters;
    int keep_count = letters.count - 1;

    while (keep_count > 0 &&
           screen_letters_get_width(font, shorter.codes, shorter.count) > max_width)
    {
        screen_letters_cut(&letters, keep_count, &shorter);
        keep_count--;
    }

    screen_letters_draw(font, x, y, align, color, shorter.codes, shorter.count);
}
