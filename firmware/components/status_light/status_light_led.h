#ifndef STATUS_LIGHT_LED_H
#define STATUS_LIGHT_LED_H

#include <stdbool.h>

#include "status_light_color.h"

// Controls the LED itself. There is one file for every type of LED: status_light_ws2812.c,
// status_light_apa102.c, and status_light_none.c for a board without LED. CMakeLists.txt picks one.

/**
 * @brief Prepare the LED.
 *
 * @return false if there is no LED, or if it doesn't work
 */
bool status_light_led_start(void);

/**
 * @brief Set the color of the LED.
 *
 * @param[in] color The color
 */
void status_light_led_set(status_light_color_t color);

#endif // STATUS_LIGHT_LED_H
