#ifndef NETWORK_WIFI_H
#define NETWORK_WIFI_H

#include <stdbool.h>
#include <stddef.h>

#include "network.h"

// The connection to the user's own Wi-Fi network.

/**
 * @brief Start Wi-Fi, and connect if a network is saved.
 */
void network_wifi_start(void);

/**
 * @brief Check if the user has chosen a Wi-Fi network.
 *
 * @return true if a network is saved
 */
bool network_wifi_is_saved(void);

/**
 * @brief Try to connect to the saved network.
 */
void network_wifi_connect(void);

/**
 * @brief Stop connecting, because searching for networks doesn't work at the same time.
 */
void network_wifi_pause(void);

/**
 * @brief Allow connecting again after network_wifi_pause().
 */
void network_wifi_resume(void);

/**
 * @brief Limit the power of the Wi-Fi radio. Call this again after every change of the Wi-Fi mode.
 *
 * Short power peaks can restart the stick on a weak USB port.
 */
void network_wifi_limit_power(void);

/**
 * @brief Get the kind of problem of the last connection.
 *
 * @return The problem, or NETWORK_PROBLEM_NONE if it didn't fail
 */
network_problem_t network_wifi_get_problem(void);

/**
 * @brief Get the reason why the last connection failed.
 *
 * @return A message for the user, or NULL if it didn't fail
 */
const char* network_wifi_get_error(void);

/**
 * @brief Get the IP address of the stick.
 *
 * @param[out] ip Gets the address. It doesn't change if there is no address.
 * @param[in] size Size of ip
 */
void network_wifi_get_ip(char* ip, size_t size);

/**
 * @brief Get how strong the signal is.
 *
 * @return The strength in dBm, or 0 if it is not known
 */
int network_wifi_get_signal_dbm(void);

#endif // NETWORK_WIFI_H
