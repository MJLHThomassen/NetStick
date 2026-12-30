#ifndef SYNC_PAIRING_H
#define SYNC_PAIRING_H

#include <stdbool.h>

// Pairing connects the stick to a server. The user enters a code from the dashboard on the stick's
// web page. The server gives a token for that code. With the token, the server knows this stick.

/**
 * @brief Check if the user entered a new pairing code.
 *
 * @return true if there is a code
 */
bool sync_pairing_is_requested(void);

/**
 * @brief Pair with the new server.
 *
 * @return Seconds until the next try, or 0 if the server answered
 */
int sync_pairing_run(void);

/**
 * @brief Use the server that the stick is paired with, for all next requests.
 */
void sync_pairing_use_saved_server(void);

#endif // SYNC_PAIRING_H
