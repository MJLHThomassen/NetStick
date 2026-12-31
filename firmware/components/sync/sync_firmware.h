#ifndef SYNC_FIRMWARE_H
#define SYNC_FIRMWARE_H

#include <stdbool.h>

#include <cJSON.h>

// Updates the firmware when the user asks for it in the dashboard. See firmware_update.h.

typedef enum sync_firmware_result_e
{
    SYNC_FIRMWARE_READY,  // it is on the stick, and starts when the machine is quiet
    SYNC_FIRMWARE_LOST,   // the connection was lost. Try again.
    SYNC_FIRMWARE_FAILED, // trying again doesn't help
} sync_firmware_result_t;

/**
 * @brief Download new firmware. The machine can keep using the drive.
 *
 * @param[in] task The task from the server
 * @param[out] message Gets a message for the user if it failed
 *
 * @return The result
 */
sync_firmware_result_t sync_firmware_download(const cJSON* task, const char** message);

/**
 * @brief Do the next step of an update: start the new firmware, or tell the server that it failed.
 *
 * Call this after the server answered.
 */
void sync_firmware_run(void);

#endif // SYNC_FIRMWARE_H
