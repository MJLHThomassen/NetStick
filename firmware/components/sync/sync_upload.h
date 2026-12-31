#ifndef SYNC_UPLOAD_H
#define SYNC_UPLOAD_H

#include <stddef.h>
#include <stdint.h>

#include "sync.h"

// Sends one file from the drive to the server.

typedef enum sync_upload_result_e
{
    SYNC_UPLOAD_OK,
    SYNC_UPLOAD_BUSY,   // the machine just wrote to the drive. Try again in a moment.
    SYNC_UPLOAD_LOST,   // the connection was lost. Try again.
    SYNC_UPLOAD_EXISTS, // the server already has a different file with this name
    SYNC_UPLOAD_FAILED, // trying again doesn't help
} sync_upload_result_t;

/**
 * @brief A function that hears how much is sent.
 */
typedef void (*sync_upload_progress_t)(uint32_t sent_bytes, uint32_t total_bytes);

/**
 * @brief Send a file. The machine can keep reading the drive.
 *
 * @param[in] path The path on the drive, for example "Flowers/Tulip.pes"
 * @param[in] url_path Where to send it, for example "/api/device/tasks/12"
 * @param[in] progress Hears how much is sent, or NULL
 * @param[out] message Gets a message for the user if it didn't work. Has room for SYNC_MESSAGE_SIZE
 *                     bytes.
 *
 * @return The result
 */
sync_upload_result_t sync_upload_run(
    const char* path, const char* url_path, sync_upload_progress_t progress, char* message
);

#endif // SYNC_UPLOAD_H
