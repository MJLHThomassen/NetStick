#ifndef SYNC_H
#define SYNC_H

#include <stddef.h>

// Keeps the files on the drive the same as on the server. See docs/sync-protocol.md.

// Room for the message of sync_get_message().
#define SYNC_MESSAGE_SIZE 200

typedef enum sync_state_e
{
    SYNC_STATE_NOT_PAIRED,
    SYNC_STATE_PAIRING,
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

#endif // SYNC_H
