// The screen of the mock stick. It uses the code of the real screen, so the pictures are the same.
// The rest of the stick is not here: tools/mock-stick/screen.ts sends the state as text.

#include <stdlib.h>
#include <string.h>

#include <qrcode.h>

#include "screen.c"

#define INPUT_SIZE     4096
#define QR_BLOCK_COUNT (33 * 33)

/**
 * @brief What the stick is doing with new firmware. FIRMWARE_STATES in screen.ts has the same order.
 */
typedef enum firmware_state_e
{
    FIRMWARE_STATE_NONE,
    FIRMWARE_STATE_AVAILABLE,
    FIRMWARE_STATE_STARTING,
    FIRMWARE_STATE_COPYING,
    FIRMWARE_STATE_WAITING,
    FIRMWARE_STATE_INSTALLING,
} firmware_state_t;

#define EXPORT(NAME) __attribute__((export_name(NAME)))

const uint8_t mock_fonts[] asm("_binary_fonts_bin_start") = {
#embed "fonts.bin"
};
const uint8_t mock_icons[] asm("_binary_icons_bin_start") = {
#embed "icons.bin"
};

static char s_input[INPUT_SIZE];
static const char* s_next_line;
static char s_screen_setting[SETTINGS_SCREEN_SIZE];
static int64_t s_time_ms;

// ---- Read the state

/**
 * @brief Read the next line of the input.
 */
static void read_text(char* text, size_t size)
{
    size_t length = strcspn(s_next_line, "\n");
    size_t copied = length < size ? length : size - 1;
    memcpy(text, s_next_line, copied);
    text[copied] = '\0';
    s_next_line += length + (s_next_line[length] == '\n' ? 1 : 0);
}

static int64_t read_number(void)
{
    char text[24];
    read_text(text, sizeof(text));
    return strtoll(text, NULL, 10);
}

/**
 * @brief Read everything from the input. makeInput() in screen.ts has the same order.
 */
void screen_state_read(screen_state_t* state)
{
    s_next_line = s_input;
    read_text(s_screen_setting, sizeof(s_screen_setting));

    state->is_machine_connected = true;
    state->network = NETWORK_STATE_ONLINE;
    state->has_wifi = true;
    state->was_online = true;
    state->signal_dbm = (int)read_number();
    read_text(state->wifi_name, sizeof(state->wifi_name));
    read_text(state->hostname, sizeof(state->hostname));
    read_text(state->ip, sizeof(state->ip));

    state->sync = (sync_state_t)read_number();
    read_text(state->server, sizeof(state->server));
    read_text(state->stick_name, sizeof(state->stick_name));
    state->seconds_since_sync = (int)read_number();
    read_text(state->conflict, sizeof(state->conflict));

    state->is_drive_ok = true;
    state->is_drive_taken = read_number() != 0;
    state->is_drive_full = read_number() != 0;
    state->total_bytes = (uint64_t)read_number();
    state->free_bytes = (uint64_t)read_number();
    state->downloaded_count = (int)read_number();
    state->download_count = (int)read_number();

    state->files.count = (int)read_number();
    read_text(state->files.name, sizeof(state->files.name));
    read_text(state->files.folder, sizeof(state->files.folder));
    read_text(state->files.date, sizeof(state->files.date));

    firmware_state_t firmware = (firmware_state_t)read_number();
    state->is_firmware_available =
        firmware == FIRMWARE_STATE_AVAILABLE || firmware == FIRMWARE_STATE_STARTING;
    state->is_firmware_loading = firmware == FIRMWARE_STATE_COPYING;
    state->is_firmware_waiting = firmware == FIRMWARE_STATE_WAITING;
    state->is_firmware_busy = firmware == FIRMWARE_STATE_INSTALLING;
    read_text(state->firmware_version, sizeof(state->firmware_version));
}

bool screen_state_has_problem(const screen_state_t* state)
{
    return state->sync == SYNC_STATE_WAITING || state->sync == SYNC_STATE_FAILED;
}

bool settings_read(const char* key, char* value, size_t size)
{
    strlcpy(value, s_screen_setting, size);
    return value[0] != '\0';
}

bool settings_save(const char* key, const char* value)
{
    return false;
}

// ---- The parts of the chip that the screen uses

int64_t esp_timer_get_time(void)
{
    return s_time_ms * 1000;
}

uint32_t esp_rom_crc32_le(uint32_t checksum, const uint8_t* data, uint32_t length)
{
    return 0;
}

bool screen_panel_start(void)
{
    return true;
}

void screen_panel_turn_on_light(void)
{
}

void screen_panel_show(uint16_t* pixels, int turn)
{
}

void screen_files_start(void)
{
}

/**
 * @brief Make a QR code in JavaScript.
 *
 * @return The number of blocks in a row, or 0 if the text doesn't fit
 */
__attribute__((import_module("mock"), import_name("make_qr"))) int mock_make_qr(
    const char* text, uint8_t* blocks
);

static uint8_t s_qr_blocks[QR_BLOCK_COUNT];
static int s_qr_size;

esp_err_t esp_qrcode_generate(esp_qrcode_config_t* config, const char* text)
{
    s_qr_size = mock_make_qr(text, s_qr_blocks);
    if (s_qr_size == 0)
    {
        return ESP_FAIL;
    }

    config->display_func(s_qr_blocks);
    return ESP_OK;
}

int esp_qrcode_get_size(esp_qrcode_handle_t code)
{
    return s_qr_size;
}

bool esp_qrcode_get_module(esp_qrcode_handle_t code, int x, int y)
{
    return code[y * s_qr_size + x] != 0;
}

// ---- The functions for screen.ts

EXPORT("get_input") char* mock_get_input(void)
{
    return s_input;
}

EXPORT("start") void mock_start(void)
{
    screen_start();
}

EXPORT("set_reset_countdown") void mock_set_reset_countdown(int seconds_left)
{
    screen_set_reset_countdown(seconds_left);
}

EXPORT("show_access") void mock_show_access(int seconds)
{
    screen_show_access(seconds);
}

/**
 * @brief Draw what the screen shows now.
 *
 * @param[in] time_ms Milliseconds since the start
 *
 * @return The pixels
 */
EXPORT("draw") uint16_t* mock_draw(int time_ms)
{
    s_time_ms = time_ms;
    screen_state_read(&s_state);
    const screen_settings_t settings = screen_settings_read();

    if (time_ms < LOGO_MS)
    {
        const screen_moment_t moment = {0};
        bool is_upright = settings.turn == 90 || settings.turn == 270;
        screen_message_draw(SCREEN_MESSAGE_LOGO, &s_state, &moment, is_upright);
    }
    else
    {
        draw(&settings, time_ms);
    }

    return screen_canvas_get_pixels();
}

/**
 * @brief Draw one page for the preview.
 *
 * @param[in] page The number of the page
 *
 * @return The pixels, or NULL if the page has nothing to show now
 */
EXPORT("draw_preview") uint16_t* mock_draw_preview(int page, bool is_upright)
{
    static uint16_t pixels[SCREEN_PIXEL_COUNT];
    screen_state_read(&s_state);
    return screen_draw_preview((screen_page_t)page, is_upright, pixels) ? pixels : NULL;
}
