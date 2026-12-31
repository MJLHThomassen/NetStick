#ifndef SYNC_MISSING_H
#define SYNC_MISSING_H

#include <stdbool.h>

// Finds out if someone deleted a synced file on the machine or a PC, so the stick can put it back.

/**
 * @brief Check if synced files were deleted since the last time.
 *
 * This only looks at the drive after the stick starts, and after the machine wrote something.
 *
 * @return true if there are new missing files
 */
bool sync_missing_check(void);

/**
 * @brief Remember which files are still missing after an update.
 *
 * A file can stay missing, for example because it doesn't fit. Without this, the stick would try
 * again and again. Call it before storage_give().
 */
void sync_missing_remember(void);

#endif // SYNC_MISSING_H
