#ifndef NETWORK_INTERNAL_H
#define NETWORK_INTERNAL_H

// Functions of network.c for the other files in this component.

/**
 * @brief Call this when the stick is connected and has an IP address.
 */
void network_handle_connected(void);

/**
 * @brief Call this when the connection is lost or failed.
 */
void network_handle_disconnected(void);

/**
 * @brief Open the setup network, unless the stick is online.
 */
void network_open_setup(void);

#endif // NETWORK_INTERNAL_H
