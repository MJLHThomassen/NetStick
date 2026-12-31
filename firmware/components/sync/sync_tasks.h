#ifndef SYNC_TASKS_H
#define SYNC_TASKS_H

#include <stdbool.h>

// The server can't connect to the stick, so the stick asks if there is something to do. The server
// keeps the request open until there is a task, or until something changed for the stick.

/**
 * @brief Ask the server for tasks, wait for them, and do them.
 *
 * @param[in] max_seconds How long to wait
 * @param[in] should_stop Is called while waiting. Returns true to stop.
 *
 * @return true if the stick has to sync now, false if it has to wait first
 */
bool sync_tasks_run(int max_seconds, bool (*should_stop)(void));

/**
 * @brief Forget that an older server doesn't know tasks.
 */
void sync_tasks_reset(void);

#endif // SYNC_TASKS_H
