#ifndef SYNC_STATE_H
#define SYNC_STATE_H

#include "sync.h"

// The state that the user sees. sync_get_state() and sync_get_message() are in sync_state.c too.

/**
 * @brief Prepare the state. Call this first.
 */
void sync_state_start(void);

/**
 * @brief Set the state and the message for the user.
 *
 * @param[in] state The new state
 * @param[in] format The message, like in printf()
 */
void sync_state_set(sync_state_t state, const char* format, ...)
    __attribute__((format(printf, 2, 3)));

#endif // SYNC_STATE_H
