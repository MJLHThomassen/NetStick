#ifndef NETWORK_WATCH_H
#define NETWORK_WATCH_H

/**
 * @brief Watch the connection.
 *
 * Opens the setup network when the Wi-Fi is gone for too long, and keeps trying to connect.
 */
void network_watch_start(void);

#endif // NETWORK_WATCH_H
