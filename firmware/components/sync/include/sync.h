#ifndef SYNC_H
#define SYNC_H

#include <stdbool.h>
#include <stddef.h>

// Keeps the files on the drive the same as on the server. See docs/sync-protocol.md.

// Room for the message of sync_get_message().
#define SYNC_MESSAGE_SIZE 200

typedef enum sync_state_e
{
    SYNC_STATE_NOT_PAIRED,
    SYNC_STATE_PAIRING,
    SYNC_STATE_NO_ANSWER,  // still pairing, but nothing answers at the server address
    SYNC_STATE_REMOVED,    // the server doesn't know this stick anymore
    SYNC_STATE_CONNECTING, // no answer from the server yet
    SYNC_STATE_OFFLINE,    // the server can't be reached
    SYNC_STATE_WAITING,    // there are changes, but the machine is using the drive
    SYNC_STATE_UPDATING,
    SYNC_STATE_FAILED,
    SYNC_STATE_OK,
} sync_state_t;

/**
 * @brief Read the list of synced files, and clean up after a power cut.
 *
 * Call this after storage_start() and before storage_show_to_machine().
 */
void sync_prepare(void);

/**
 * @brief Start to sync with the server.
 */
void sync_start(void);

/**
 * @brief Sync now. Uses the new server address and pairing code if there are any.
 */
void sync_run_now(void);

/**
 * @brief Get the state of the sync.
 *
 * @return The state
 */
sync_state_t sync_get_state(void);

/**
 * @brief Get the state and a message for the user.
 *
 * @param[out] message Gets the message
 * @param[in] size Size of message. Use SYNC_MESSAGE_SIZE.
 *
 * @return The state
 */
sync_state_t sync_get_message(char* message, size_t size);

/**
 * @brief Get how far the update is.
 *
 * @param[out] done_count Gets the number of files that are checked
 * @param[out] total_count Gets the number of all files, or 0 if this is not known yet
 */
void sync_get_progress(int* done_count, int* total_count);

/**
 * @brief Get how many files the stick has downloaded in this update.
 *
 * @param[out] done_count Gets the number of new files that are on the drive now
 * @param[out] total_count Gets the number of files to download, or 0 if there are none
 */
void sync_get_download_progress(int* done_count, int* total_count);

/**
 * @brief Check if the last update failed because there is no room for a file.
 *
 * @return true if the drive is full
 */
bool sync_is_drive_full(void);

/**
 * @brief Get how long ago the drive was the same as the server.
 *
 * @return Seconds, or -1 if this was not checked since the stick started
 */
int sync_get_seconds_since_sync(void);

/**
 * @brief Get a file that was not synced, because the user has a different file with the same name.
 *
 * @param[in] index 0 for the first file, 1 for the second file
 * @param[out] path Gets the path, like "Flowers/Tulip.pes"
 * @param[in] size Size of path
 *
 * @return false if there are no more files
 */
bool sync_get_conflict(int index, char* path, size_t size);

#endif // SYNC_H
