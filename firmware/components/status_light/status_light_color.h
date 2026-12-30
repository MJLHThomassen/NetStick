#ifndef STATUS_LIGHT_COLOR_H
#define STATUS_LIGHT_COLOR_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief A color. Every part goes from 0 to 255, but the LED is very bright, so we use low numbers.
 */
typedef struct status_light_color_s
{
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} status_light_color_t;

/**
 * @brief Choose the color for the state of the stick.
 *
 * @param[in] time_ms The time since the light started. It decides if a blinking light is on or off.
 * @param[in] is_button_held true while the button is held
 *
 * @return The color
 */
status_light_color_t status_light_color_get(uint32_t time_ms, bool is_button_held);

/**
 * @brief Check if two colors are the same.
 *
 * @return true if they are the same
 */
bool status_light_color_equals(status_light_color_t a, status_light_color_t b);

#endif // STATUS_LIGHT_COLOR_H
