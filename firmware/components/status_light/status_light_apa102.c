// The APA102 is an LED with a data wire and a clock wire. For every bit, the data wire is set first.
// Then the clock wire goes high and low again, to tell the LED that it can read the bit.
#include "status_light_led.h"

#include <stddef.h>

#include <driver/gpio.h>
#include <sdkconfig.h>

#define DATA_PIN  CONFIG_NETSTICK_LED_GPIO
#define CLOCK_PIN CONFIG_NETSTICK_LED_CLK_GPIO

#define FULL_BRIGHTNESS 0xFF

static void send_byte(uint8_t byte)
{
    // The highest bit goes first.
    for (int bit = 7; bit >= 0; bit--)
    {
        gpio_set_level(DATA_PIN, (byte >> bit) & 1);
        gpio_set_level(CLOCK_PIN, 1);
        gpio_set_level(CLOCK_PIN, 0);
    }
}

static void send_bytes(const uint8_t* bytes, size_t count)
{
    for (size_t i = 0; i < count; i++)
    {
        send_byte(bytes[i]);
    }
}

bool status_light_led_start(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = (1ULL << DATA_PIN) | (1ULL << CLOCK_PIN),
        .mode = GPIO_MODE_OUTPUT,
    };

    return gpio_config(&config) == ESP_OK;
}

void status_light_led_set(status_light_color_t color)
{
    const uint8_t start[] = {0x00, 0x00, 0x00, 0x00};
    const uint8_t light[] = {FULL_BRIGHTNESS, color.blue, color.green, color.red};
    const uint8_t end[] = {0xFF, 0xFF, 0xFF, 0xFF};

    send_bytes(start, sizeof(start));
    send_bytes(light, sizeof(light));
    send_bytes(end, sizeof(end));
}
