#ifndef SYNC_ABOUT_H
#define SYNC_ABOUT_H

// Tells the server the settings of the stick, so that the user can change them in the dashboard.

/**
 * @brief Send the settings, if the server doesn't have them yet.
 */
void sync_about_send(void);

/**
 * @brief Forget what the server knows, so that the settings are sent again.
 */
void sync_about_reset(void);

#endif // SYNC_ABOUT_H
