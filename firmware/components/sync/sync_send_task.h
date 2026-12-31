#ifndef SYNC_SEND_TASK_H
#define SYNC_SEND_TASK_H

#include <stdbool.h>

// The part of sync_send.c for the sync task.

/**
 * @brief Prepare to send files. Call this once, before the other functions.
 */
void sync_send_prepare(void);

/**
 * @brief Send the file that the user chose, if there is one.
 *
 * @return true if the server has a new file now
 */
bool sync_send_run(void);

/**
 * @brief Check if a file still has to be sent.
 *
 * @return true if sync_send_run() has something to do
 */
bool sync_send_is_waiting(void);

/**
 * @brief Give up, because the server can't be reached.
 *
 * @param[in] message The reason, for the user
 */
void sync_send_give_up(const char* message);

#endif // SYNC_SEND_TASK_H
