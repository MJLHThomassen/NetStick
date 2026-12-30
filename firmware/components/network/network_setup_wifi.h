#ifndef NETWORK_SETUP_WIFI_H
#define NETWORK_SETUP_WIFI_H

#include <stdbool.h>

// The stick's own Wi-Fi network. The user connects a phone to it to set up the stick.

/**
 * @brief Prepare the setup network. Call this once.
 */
void network_setup_wifi_start(void);

/**
 * @brief Open the setup network.
 *
 * @return true if it is open
 */
bool network_setup_wifi_open(void);

/**
 * @brief Close the setup network.
 */
void network_setup_wifi_close(void);

/**
 * @brief Check if somebody is connected to the setup network.
 *
 * @return true if a phone or PC is connected
 */
bool network_setup_wifi_is_used(void);

#endif // NETWORK_SETUP_WIFI_H
