// Based on the customize-screen branch of Embroidery Connect, see THIRD-PARTY-NOTICES.md.
#include "screen_panel.h"

#include <stddef.h>

#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_lcd_panel_io.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <sdkconfig.h>

#include "screen_canvas.h"

#define SPI_BUS       SPI2_HOST
#define SPEED_HZ      (20 * 1000 * 1000)
#define MAX_WAIT_MS   500
#define RESET_MS      20
#define START_MS      120
#define PICTURE_BYTES (SCREEN_CANVAS_PIXEL_COUNT * sizeof(uint16_t))
#define LIGHT_PIN     CONFIG_NETSTICK_SCREEN_LIGHT_GPIO

// The chip can drive a larger panel. Ours starts at this column and row of its memory.
#define FIRST_LONG  1
#define FIRST_SHORT 26

// Commands of the ST7735.
#define COMMAND_WAKE_UP 0x11
#define COMMAND_COLUMNS 0x2A
#define COMMAND_ROWS    0x2B
#define COMMAND_PIXELS  0x2C
#define COMMAND_TURN    0x36

// Bits for COMMAND_TURN.
#define TURN_FLIP_ROWS    0x80
#define TURN_FLIP_COLUMNS 0x40
#define TURN_SWAP         0x20 // rows become columns
#define TURN_BLUE_FIRST   0x08 // the panel has blue where the chip expects red

/**
 * @brief A command with its data.
 */
typedef struct command_s
{
    uint8_t number;
    uint8_t size;
    uint8_t data[16];
} command_t;

// These come from the example of LilyGO for the T-Dongle-S3. Most of them set voltages.
static const command_t START_COMMANDS[] = {
    {0xB1, 3, {0x05, 0x3A, 0x3A}},
    {0xB2, 3, {0x05, 0x3A, 0x3A}},
    {0xB3, 6, {0x05, 0x3A, 0x3A, 0x05, 0x3A, 0x3A}},
    {0xB4, 1, {0x03}},
    {0xC0, 3, {0x62, 0x02, 0x04}},
    {0xC1, 1, {0xC0}},
    {0xC2, 2, {0x0D, 0x00}},
    {0xC3, 2, {0x8D, 0x6A}},
    {0xC4, 2, {0x8D, 0xEE}},
    {0xC5, 1, {0x0E}},
    {0x21, 0, {0}},    // show the colors the other way around
    {0x3A, 1, {0x05}}, // 16 bits for every pixel
    {0xE0,
     16,
     {0x10,
      0x0E,
      0x02,
      0x03,
      0x0E,
      0x07,
      0x02,
      0x07,
      0x0A,
      0x12,
      0x27,
      0x37,
      0x00,
      0x0D,
      0x0E,
      0x10}},
    {0xE1,
     16,
     {0x10,
      0x0E,
      0x03,
      0x03,
      0x0F,
      0x06,
      0x02,
      0x08,
      0x0A,
      0x13,
      0x26,
      0x36,
      0x00,
      0x0D,
      0x0E,
      0x10}},
    {0x13, 0, {0}}, // normal mode
    {0x29, 0, {0}}, // turn on the picture
};

static const char* TAG = "screen_panel";

static esp_lcd_panel_io_handle_t s_panel;
static SemaphoreHandle_t s_is_sent;

/**
 * @brief Tell the task that the picture is sent. The hardware calls this.
 */
static bool handle_sent(
    esp_lcd_panel_io_handle_t panel, esp_lcd_panel_io_event_data_t* event, void* argument
)
{
    BaseType_t has_woken_task = pdFALSE;
    xSemaphoreGiveFromISR(s_is_sent, &has_woken_task);
    return has_woken_task == pdTRUE;
}

static bool send_command(uint8_t number, const uint8_t* data, size_t size)
{
    return esp_lcd_panel_io_tx_param(s_panel, number, size > 0 ? data : NULL, size) == ESP_OK;
}

static bool start_pins(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = (1ULL << CONFIG_NETSTICK_SCREEN_RESET_GPIO) | (1ULL << LIGHT_PIN),
        .mode = GPIO_MODE_OUTPUT,
    };

    gpio_set_level(LIGHT_PIN, 1); // 1 is off
    return gpio_config(&config) == ESP_OK;
}

static bool start_bus(void)
{
    const spi_bus_config_t bus = {
        .mosi_io_num = CONFIG_NETSTICK_SCREEN_DATA_GPIO,
        .miso_io_num = -1, // the panel never answers
        .sclk_io_num = CONFIG_NETSTICK_SCREEN_CLK_GPIO,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = PICTURE_BYTES,
    };
    const esp_lcd_panel_io_spi_config_t panel = {
        .cs_gpio_num = CONFIG_NETSTICK_SCREEN_CS_GPIO,
        .dc_gpio_num = CONFIG_NETSTICK_SCREEN_DC_GPIO,
        .spi_mode = 0,
        .pclk_hz = SPEED_HZ,
        .trans_queue_depth = 4,
        .on_color_trans_done = handle_sent,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };

    return spi_bus_initialize(SPI_BUS, &bus, SPI_DMA_CH_AUTO) == ESP_OK &&
           esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI_BUS, &panel, &s_panel) == ESP_OK;
}

static bool start_chip(void)
{
    gpio_set_level(CONFIG_NETSTICK_SCREEN_RESET_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(RESET_MS));
    gpio_set_level(CONFIG_NETSTICK_SCREEN_RESET_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(START_MS));

    bool ok = send_command(COMMAND_WAKE_UP, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(START_MS));

    for (size_t i = 0; i < sizeof(START_COMMANDS) / sizeof(START_COMMANDS[0]); i++)
    {
        const command_t* command = &START_COMMANDS[i];
        ok = send_command(command->number, command->data, command->size) && ok;
    }

    return ok;
}

bool screen_panel_start(void)
{
    s_is_sent = xSemaphoreCreateBinary();
    return s_is_sent != NULL && start_pins() && start_bus() && start_chip();
}

static uint8_t get_turn_bits(int turn)
{
    switch (turn)
    {
        case 90:
            return 0; // the panel itself is upright
        case 180:
            return TURN_SWAP | TURN_FLIP_COLUMNS;
        case 270:
            return TURN_FLIP_COLUMNS | TURN_FLIP_ROWS;
        default:
            return TURN_SWAP | TURN_FLIP_ROWS;
    }
}

/**
 * @brief Tell the chip where the picture goes.
 */
static bool set_area(uint8_t command, int first, int size)
{
    int last = first + size - 1;
    const uint8_t data[] = {
        (uint8_t)(first >> 8), (uint8_t)first, (uint8_t)(last >> 8), (uint8_t)last
    };
    return send_command(command, data, sizeof(data));
}

static bool prepare_picture(int turn)
{
    bool is_upright = turn == 90 || turn == 270;
    const uint8_t turn_bits = get_turn_bits(turn) | TURN_BLUE_FIRST;

    int first_column = is_upright ? FIRST_SHORT : FIRST_LONG;
    int first_row = is_upright ? FIRST_LONG : FIRST_SHORT;
    int width = is_upright ? SCREEN_CANVAS_SHORT_SIDE : SCREEN_CANVAS_LONG_SIDE;
    int height = is_upright ? SCREEN_CANVAS_LONG_SIDE : SCREEN_CANVAS_SHORT_SIDE;

    return send_command(COMMAND_TURN, &turn_bits, sizeof(turn_bits)) &&
           set_area(COMMAND_COLUMNS, first_column, width) &&
           set_area(COMMAND_ROWS, first_row, height);
}

void screen_panel_show(uint16_t* pixels, int turn)
{
    // The panel wants the two bytes of a pixel in the other order.
    for (int i = 0; i < SCREEN_CANVAS_PIXEL_COUNT; i++)
    {
        pixels[i] = __builtin_bswap16(pixels[i]);
    }

    if (!prepare_picture(turn) ||
        esp_lcd_panel_io_tx_color(s_panel, COMMAND_PIXELS, pixels, PICTURE_BYTES) != ESP_OK)
    {
        ESP_LOGW(TAG, "can't send the picture");
        return;
    }

    xSemaphoreTake(s_is_sent, pdMS_TO_TICKS(MAX_WAIT_MS));
}

void screen_panel_turn_on_light(void)
{
    gpio_set_level(LIGHT_PIN, 0); // 0 is on
}
