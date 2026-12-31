#ifndef SYNC_DISCONNECT_H
#define SYNC_DISCONNECT_H

#include <stdbool.h>

// Use the stick without a server. The other functions for this are in sync.h.

/**
 * @brief Check if the stick is used without a server.
 *
 * @return true if no server is saved, and the user also doesn't want to pair with one
 */
bool sync_disconnect_is_alone(void);

/**
 * @brief Check if sync_disconnect() was called.
 *
 * @return true if the server is still there
 */
bool sync_disconnect_is_requested(void);

/**
 * @brief Disconnect from the server. All files stay on the drive and belong to the user.
 *
 * @param[in] is_online true if the stick can tell the server about it
 *
 * @return Seconds until the next step
 */
int sync_disconnect_run(bool is_online);

/**
 * @brief Forget which files came from a server, if the stick doesn't have one.
 *
 * An SD card can still have a list of another stick. Call this before the machine has the drive.
 */
void sync_disconnect_clean_up(void);

#endif // SYNC_DISCONNECT_H
