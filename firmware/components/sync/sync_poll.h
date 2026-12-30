#ifndef SYNC_POLL_H
#define SYNC_POLL_H

#include <stdbool.h>

/**
 * @brief Ask the server for changes, and update the drive if there are any.
 *
 * @return false if the server can't be reached or doesn't know this stick
 */
bool sync_poll_run(void);

/**
 * @brief Get how often the server wants the stick to ask for changes.
 *
 * @return The number of seconds
 */
int sync_poll_get_interval_s(void);

#endif // SYNC_POLL_H
