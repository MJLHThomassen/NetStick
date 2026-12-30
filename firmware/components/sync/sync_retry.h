#ifndef SYNC_RETRY_H
#define SYNC_RETRY_H

#include <stdbool.h>

// Decides when to try again after an update failed. An update takes the drive away from the machine,
// so the stick must not do that again and again.

/**
 * @brief Check if the stick may update to this revision now.
 *
 * @param[in] revision The version of the files on the server
 *
 * @return false if this revision failed a short time ago
 */
bool sync_retry_is_allowed(const char* revision);

/**
 * @brief Remember that an update failed.
 *
 * @param[in] revision The version of the files on the server
 * @param[in] needs_user true if trying again only helps after the user does something
 */
void sync_retry_add_failure(const char* revision, bool needs_user);

/**
 * @brief Forget the last failure.
 */
void sync_retry_clear(void);

/**
 * @brief Allow one update now, even if the last one failed a short time ago.
 */
void sync_retry_allow_now(void);

#endif // SYNC_RETRY_H
