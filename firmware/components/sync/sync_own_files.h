#ifndef SYNC_OWN_FILES_H
#define SYNC_OWN_FILES_H

// Tells the server which files the user put on the drive. The dashboard shows them.

/**
 * @brief Make a new list with the next sync_own_files_send(), because the drive changed.
 */
void sync_own_files_request(void);

/**
 * @brief Forget what the server knows, so that the list is always sent the next time.
 */
void sync_own_files_reset(void);

/**
 * @brief Send the list to the server, if it changed.
 */
void sync_own_files_send(void);

#endif // SYNC_OWN_FILES_H
