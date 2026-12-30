#pragma once
#include <stdbool.h>

/** Start the status light. It shows the state of the stick by itself. */
void led_start(void);

/** Blink white while the button is held. */
void led_set_held(bool held);
