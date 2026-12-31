#include "screen.h"

#include <stdint.h>
#include <string.h>

#include <esp_log.h>
#include <esp_rom_crc.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "screen_canvas.h"
#include "screen_files.h"
#include "screen_message.h"
#include "screen_page.h"
#include "screen_panel.h"
#include "screen_settings.h"
#include "screen_state.h"
#include "screen_turns.h"

#define TASK_STACK_SIZE 8192
#define TASK_PRIORITY   2
#define DRAW_MS         100
#define READ_MS         500 // how often to read the state of the stick
#define LOGO_MS         1500
#define UPDATED_MS      4000
#define MS_PER_SECOND   1000

static const char* TAG = "screen";

static volatile int s_reset_seconds;
static volatile int s_access_seconds;      // the start of the countdown
static volatile int64_t s_access_until_ms; // the end of the countdown
static screen_state_t s_state;             // not on the stack, because it is large

// Take this before you use the canvas or s_state. The preview uses them from another task.
static SemaphoreHandle_t s_lock;

static int64_t get_time_ms(void)
{
    return esp_timer_get_time() / 1000;
}

/**
 * @brief Check if an update ended a few seconds ago.
 */
static bool is_just_updated(int64_t time_ms)
{
    static bool was_updating;
    static int64_t updated_ms = -UPDATED_MS;

    bool is_updating = s_state.sync == SYNC_STATE_UPDATING;
    if (was_updating && s_state.sync == SYNC_STATE_OK)
    {
        updated_ms = time_ms;
    }
    was_updating = is_updating;

    return time_ms - updated_ms < UPDATED_MS;
}

static screen_moment_t get_moment(int64_t time_ms)
{
    int64_t access_ms = s_access_until_ms - time_ms;

    return (screen_moment_t){
        .time_ms = time_ms,
        .is_just_updated = is_just_updated(time_ms),
        .reset_seconds = s_reset_seconds,
        .access_seconds = access_ms > 0 ? (int)(access_ms / MS_PER_SECOND) + 1 : 0,
        .access_seconds_from = s_access_seconds,
    };
}

/**
 * @brief Send the picture to the panel, but only if it is different from the last one.
 */
static void show(int turn)
{
    static uint32_t shown_checksum;
    static int shown_turn = -1;

    uint16_t* pixels = screen_canvas_get_pixels();
    uint32_t checksum =
        esp_rom_crc32_le(0, (const uint8_t*)pixels, SCREEN_CANVAS_PIXEL_COUNT * sizeof(*pixels));

    if (checksum != shown_checksum || turn != shown_turn)
    {
        screen_panel_show(pixels, turn);
        shown_checksum = checksum;
        shown_turn = turn;
    }
}

static void draw(const screen_settings_t* settings, int64_t time_ms)
{
    bool is_upright = settings->turn == 90 || settings->turn == 270;
    screen_moment_t moment = get_moment(time_ms);
    screen_message_t message = screen_message_choose(&s_state, &moment);

    if (message != SCREEN_MESSAGE_NONE)
    {
        screen_turns_wait(time_ms);
        screen_message_draw(message, &s_state, &moment, is_upright);
        return;
    }

    screen_turn_t turn = screen_turns_get(&s_state, settings, time_ms);
    screen_page_draw(turn.page, &s_state, is_upright);
    screen_turns_draw_bar(&turn);
}

/**
 * @brief Show the logo while the other parts of the stick start.
 */
static void show_logo(void)
{
    const screen_moment_t moment = {0};
    int turn = screen_settings_read().turn;

    xSemaphoreTake(s_lock, portMAX_DELAY);
    screen_message_draw(SCREEN_MESSAGE_LOGO, &s_state, &moment, turn == 90 || turn == 270);
    show(turn);
    xSemaphoreGive(s_lock);

    screen_panel_turn_on_light();
    vTaskDelay(pdMS_TO_TICKS(LOGO_MS));
}

static void screen_task(void* argument)
{
    if (!screen_panel_start())
    {
        ESP_LOGE(TAG, "can't start the screen");
        vTaskDelete(NULL);
    }

    show_logo();
    screen_files_start();

    screen_settings_t settings = {0};
    int64_t read_ms = -READ_MS;

    for (;;)
    {
        int64_t time_ms = get_time_ms();
        xSemaphoreTake(s_lock, portMAX_DELAY);

        if (time_ms - read_ms >= READ_MS)
        {
            screen_state_read(&s_state);
            settings = screen_settings_read();
            read_ms = time_ms;
        }

        draw(&settings, time_ms);
        show(settings.turn);

        xSemaphoreGive(s_lock);
        vTaskDelay(pdMS_TO_TICKS(DRAW_MS));
    }
}

void screen_start(void)
{
    s_lock = xSemaphoreCreateMutex();
    if (s_lock == NULL)
    {
        ESP_LOGE(TAG, "not enough memory");
        return;
    }

    xTaskCreate(screen_task, "screen", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
}

bool screen_is_available(void)
{
    return true;
}

bool screen_draw_preview(screen_page_t page, bool is_upright, uint16_t* pixels)
{
    if (s_lock == NULL)
    {
        return false;
    }

    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool is_useful = screen_page_is_useful(page, &s_state);
    if (is_useful)
    {
        screen_page_draw(page, &s_state, is_upright);
        memcpy(pixels, screen_canvas_get_pixels(), SCREEN_PIXEL_COUNT * sizeof(*pixels));
    }
    xSemaphoreGive(s_lock);

    return is_useful;
}

void screen_set_reset_countdown(int seconds_left)
{
    s_reset_seconds = seconds_left;
}

void screen_show_access(int seconds)
{
    s_access_seconds = seconds;
    s_access_until_ms = get_time_ms() + seconds * MS_PER_SECOND;
}
