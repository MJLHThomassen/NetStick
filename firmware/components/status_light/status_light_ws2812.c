// The WS2812 is an LED with one data wire. The led_strip library makes the signal for it.
#include "status_light_led.h"

#include <led_strip.h>
#include <sdkconfig.h>

#define SIGNAL_RESOLUTION_HZ (10 * 1000 * 1000)

static led_strip_handle_t s_led;

bool status_light_led_start(void)
{
    const led_strip_config_t led_config = {
        .strip_gpio_num = CONFIG_NETSTICK_LED_GPIO,
        .max_leds = 1,
        .led_model = LED_MODEL_WS2812,
    };

    // RMT is the part of the chip that makes the signal.
    const led_strip_rmt_config_t rmt_config = {
        .resolution_hz = SIGNAL_RESOLUTION_HZ,
    };

    return led_strip_new_rmt_device(&led_config, &rmt_config, &s_led) == ESP_OK;
}

void status_light_led_set(status_light_color_t color)
{
    led_strip_set_pixel(s_led, 0, color.red, color.green, color.blue);
    led_strip_refresh(s_led);
}
