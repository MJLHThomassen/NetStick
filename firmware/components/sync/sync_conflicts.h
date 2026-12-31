#ifndef SYNC_CONFLICTS_H
#define SYNC_CONFLICTS_H

// Remembers which files were not synced, because the user has a different file with the same name.
// The web page asks the user what to do. sync_get_conflict() is in sync_conflicts.c too.

/**
 * @brief Prepare the list. Call this first.
 */
void sync_conflicts_start(void);

/**
 * @brief Make the list empty.
 */
void sync_conflicts_clear(void);

/**
 * @brief Add a file. Does nothing if the list is full.
 *
 * @param[in] path The path of the file
 */
void sync_conflicts_add(const char* path);

#endif // SYNC_CONFLICTS_H
