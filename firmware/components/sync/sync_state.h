#ifndef SYNC_STATE_H
#define SYNC_STATE_H

#include "sync.h"

// The state that the user sees. The functions in sync.h that
// get the state are in sync_state.c too.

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

/**
 * @brief Set how many files are checked. sync_get_progress() is for the user.
 *
 * @param[in] done_count The files that are checked
 * @param[in] total_count All files, or 0 if this is not known yet
 */
void sync_state_set_progress(int done_count, int total_count);

/**
 * @brief Set how many files have to be downloaded, and start to count from 0.
 *
 * @param[in] total_count The number of files
 */
void sync_state_set_download_count(int total_count);

/**
 * @brief Count one more downloaded file.
 */
void sync_state_add_download(void);

/**
 * @brief Remember if there is no room for a file.
 *
 * @param[in] is_full true if the drive is full
 */
void sync_state_set_drive_full(bool is_full);

/**
 * @brief Remember that the drive is the same as the server now.
 */
void sync_state_set_synced(void);

#endif // SYNC_STATE_H
