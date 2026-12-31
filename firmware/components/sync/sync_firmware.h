#ifndef SYNC_FIRMWARE_H
#define SYNC_FIRMWARE_H

#include <stdbool.h>

// Starts new firmware when the machine is quiet. sync_firmware_download.h gets it first.

/**
 * @brief Do the next step of an update: start the new firmware, or tell the user that it failed.
 *
 * @param[in] has_server true if the server just answered
 */
void sync_firmware_run(bool has_server);

#endif // SYNC_FIRMWARE_H
