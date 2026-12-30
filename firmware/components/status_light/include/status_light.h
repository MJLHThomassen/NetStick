#ifndef STATUS_LIGHT_H
#define STATUS_LIGHT_H

#include <stdbool.h>

/**
 * @brief Start the status light. It shows the state of the stick by itself.
 *
 * The colors are explained in firmware/README.md.
 */
void status_light_start(void);

/**
 * @brief Blink white while the button is held.
 *
 * @param[in] is_held true while the button is held
 */
void status_light_set_button_held(bool is_held);

#endif // STATUS_LIGHT_H
