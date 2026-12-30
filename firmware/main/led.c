// The status light. The colours are explained in firmware/README.md.
#include "led.h"

#include <stdint.h>

#include "sdkconfig.h"

#if CONFIG_NETSTICK_LED_NONE

void led_start(void) {}
void led_set_held(bool held) {}

#else

#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "net.h"
#include "storage.h"
#include "sync.h"
#if CONFIG_NETSTICK_LED_WS2812
#include "led_strip.h"

static led_strip_handle_t s_strip;
#endif

#define TICK_MS 50

typedef struct {
    uint8_t r, g, b;
} color_t;

static const color_t OFF = {0, 0, 0}, WHITE = {20, 20, 20}, RED = {40, 0, 0}, ORANGE = {40, 12, 0},
                     GREEN = {0, 10, 0}, BLUE = {0, 0, 40}, PURPLE = {30, 0, 30};

static volatile bool s_held;

static bool light_init(void)
{
#if CONFIG_NETSTICK_LED_WS2812
    const led_strip_config_t strip = {
        .strip_gpio_num = CONFIG_NETSTICK_LED_GPIO,
        .max_leds = 1,
        .led_model = LED_MODEL_WS2812,
    };
    const led_strip_rmt_config_t rmt = {.resolution_hz = 10 * 1000 * 1000};
    return led_strip_new_rmt_device(&strip, &rmt, &s_strip) == ESP_OK;
#else
    const gpio_config_t pins = {
        .pin_bit_mask = (1ULL << CONFIG_NETSTICK_LED_GPIO) | (1ULL << CONFIG_NETSTICK_LED_CLK_GPIO),
        .mode = GPIO_MODE_OUTPUT,
    };
    return gpio_config(&pins) == ESP_OK;
#endif
}

static void light_set(color_t c)
{
#if CONFIG_NETSTICK_LED_WS2812
    led_strip_set_pixel(s_strip, 0, c.r, c.g, c.b);
    led_strip_refresh(s_strip);
#else
    const uint8_t frame[] = {0, 0, 0, 0, 0xFF, c.b, c.g, c.r, 0xFF, 0xFF, 0xFF, 0xFF};
    for (size_t i = 0; i < sizeof frame; i++) {
        for (int bit = 7; bit >= 0; bit--) {
            gpio_set_level(CONFIG_NETSTICK_LED_GPIO, (frame[i] >> bit) & 1);
            gpio_set_level(CONFIG_NETSTICK_LED_CLK_GPIO, 1);
            gpio_set_level(CONFIG_NETSTICK_LED_CLK_GPIO, 0);
        }
    }
#endif
}

static color_t current_color(uint32_t tick)
{
    const bool slow = tick / 20 % 2 == 0; // 1 second on, 1 second off
    const bool fast = tick / 4 % 2 == 0;
    if (s_held) {
        return fast ? WHITE : OFF;
    }
    if (!storage_ok()) {
        return RED;
    }
    if (storage_taken()) {
        return ORANGE;
    }
    switch (net_state()) {
    case NET_SETUP:
        return slow ? (net_error() ? RED : BLUE) : OFF;
    case NET_CONNECTING:
        return fast ? BLUE : OFF;
    default:
        break;
    }
    switch (sync_state()) {
    case SYNC_NOT_PAIRED:
    case SYNC_PAIRING:
    case SYNC_REMOVED:
        return slow ? PURPLE : OFF;
    case SYNC_OFFLINE:
    case SYNC_FAILED:
        return slow ? ORANGE : OFF;
    case SYNC_WAITING:
        return slow ? GREEN : OFF;
    default:
        return GREEN;
    }
}

static void led_task(void *arg)
{
    color_t last = {1, 1, 1};
    for (uint32_t tick = 0;; tick++) {
        color_t c = current_color(tick);
        if (c.r != last.r || c.g != last.g || c.b != last.b) {
            light_set(c);
            last = c;
        }
        vTaskDelay(pdMS_TO_TICKS(TICK_MS));
    }
}

void led_start(void)
{
    if (light_init()) {
        light_set(WHITE);
        xTaskCreate(led_task, "led", 3072, NULL, 3, NULL);
    } else {
        ESP_LOGE("led", "can't start the status light");
    }
}

void led_set_held(bool held)
{
    s_held = held;
}

#endif
