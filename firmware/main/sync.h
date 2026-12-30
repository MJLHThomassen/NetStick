#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef enum {
    SYNC_NOT_PAIRED,
    SYNC_PAIRING,
    SYNC_REMOVED,    // The server doesn't know this stick anymore
    SYNC_CONNECTING, // No answer from the server yet
    SYNC_OFFLINE,    // The server can't be reached
    SYNC_WAITING,    // There are changes, but the machine is using the drive
    SYNC_UPDATING,
    SYNC_FAILED,
    SYNC_OK,
} sync_state_t;

/** Read the list of synced files. Call this before storage_start_usb(). */
void sync_init(void);

/** Start to sync with the server. */
void sync_start(void);

/** Sync now, and use a new server address or pairing code if there is one. */
void sync_now(void);

sync_state_t sync_state(void);

/**
 * Get the state and a message for the user.
 * @return The state
 */
sync_state_t sync_message(char *message, size_t size);
