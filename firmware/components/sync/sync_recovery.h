#ifndef SYNC_RECOVERY_H
#define SYNC_RECOVERY_H

/**
 * @brief Clean up after a power cut, and read the version of the files on the drive.
 *
 * Call this when the stick starts, while it has the drive.
 */
void sync_recovery_run(void);

#endif // SYNC_RECOVERY_H
