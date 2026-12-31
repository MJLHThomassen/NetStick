#ifndef SYNC_SEND_H
#define SYNC_SEND_H

#include <stdbool.h>
#include <stdint.h>

#include "sync.h"
#include "sync_own_change.h"

// Puts one of the user's own files on the server, for the web page. The sync task sends the file, so
// that the web page doesn't have to wait.

typedef enum sync_send_state_e
{
    SYNC_SEND_STATE_NONE,    // nothing was sent yet
    SYNC_SEND_STATE_WAITING, // it starts in a moment
    SYNC_SEND_STATE_SENDING,
    SYNC_SEND_STATE_DONE,
    SYNC_SEND_STATE_FAILED,
} sync_send_state_t;

typedef struct sync_send_info_s
{
    char path[SYNC_OWN_CHANGE_PATH_SIZE];
    char message[SYNC_MESSAGE_SIZE]; // for the user, if it failed
    bool exists; // it failed, because the server already has a different file with this name
    uint32_t sent_bytes;
    uint32_t total_bytes; // 0 if this is not known yet
} sync_send_info_t;

/**
 * @brief Start to send a file. This returns right away.
 *
 * @param[in] path The path from the top of the drive, like "Flowers/Tulip.pes"
 * @param[in] can_replace true to replace a different file with this name on the server
 *
 * @return false if another file is still being sent, or if the path is too long
 */
bool sync_send_start(const char* path, bool can_replace);

/**
 * @brief Get how far the last file is.
 *
 * @param[out] info Gets everything about it
 *
 * @return The state
 */
sync_send_state_t sync_send_get(sync_send_info_t* info);

#endif // SYNC_SEND_H
