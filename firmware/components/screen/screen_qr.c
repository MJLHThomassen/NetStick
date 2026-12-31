#include "screen_qr.h"

#include <stdbool.h>
#include <string.h>

#include <qrcode.h>

#include "screen_canvas.h"

#define EDGE        2
#define MAX_VERSION 4 // the size of the code: 33 blocks wide
#define MAX_BLOCKS  33
#define TEXT_SIZE   64
#define PARTS       4 // look at 4 x 4 points in every pixel, for smooth edges
#define MAX_AMOUNT  15

// The last code. Making it takes some time, and the screen draws it many times.
static char s_text[TEXT_SIZE];
static int s_block_count;
static bool s_is_black[MAX_BLOCKS][MAX_BLOCKS];

/**
 * @brief Remember the blocks of a new code. The QR library calls this.
 */
static void keep_code(esp_qrcode_handle_t code)
{
    s_block_count = esp_qrcode_get_size(code);

    for (int row = 0; row < s_block_count; row++)
    {
        for (int column = 0; column < s_block_count; column++)
        {
            s_is_black[row][column] = esp_qrcode_get_module(code, column, row);
        }
    }
}

static bool make_code(const char* text)
{
    if (strcmp(text, s_text) == 0)
    {
        return true;
    }

    esp_qrcode_config_t config = {
        .display_func = keep_code,
        .max_qrcode_version = MAX_VERSION,
        .qrcode_ecc_level = ESP_QRCODE_ECC_LOW,
    };
    if (strlen(text) >= sizeof(s_text) || esp_qrcode_generate(&config, text) != ESP_OK)
    {
        return false;
    }

    strcpy(s_text, text);
    return true;
}

/**
 * @brief Get how black a pixel is. A block is not always a whole number of pixels wide.
 *
 * @return From 0 (white) to 15 (black)
 */
static int get_amount(int x, int y, int size)
{
    int black_count = 0;

    for (int part_y = 0; part_y < PARTS; part_y++)
    {
        for (int part_x = 0; part_x < PARTS; part_x++)
        {
            // Twice the position, plus 1, is the middle of a part.
            int column = ((x * PARTS + part_x) * 2 + 1) * s_block_count / (size * PARTS * 2);
            int row = ((y * PARTS + part_y) * 2 + 1) * s_block_count / (size * PARTS * 2);
            black_count += s_is_black[row][column] ? 1 : 0;
        }
    }

    return black_count * MAX_AMOUNT / (PARTS * PARTS);
}

void screen_qr_draw(const char* text, int size)
{
    screen_canvas_fill(0, 0, size + 2 * EDGE, size + 2 * EDGE, SCREEN_COLOR_WHITE);

    if (!make_code(text))
    {
        return;
    }

    for (int y = 0; y < size; y++)
    {
        for (int x = 0; x < size; x++)
        {
            screen_canvas_mix(EDGE + x, EDGE + y, 0x000000, get_amount(x, y, size));
        }
    }
}
