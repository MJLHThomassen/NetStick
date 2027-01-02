#ifndef NETWORK_H
#define NETWORK_H

#include <stdbool.h>
#include <stddef.h>

// Room for an IP address as text, like "192.168.100.200".
#define NETWORK_IP_SIZE 16

typedef enum network_state_e
{
    NETWORK_STATE_SETUP,      // the stick has its own Wi-Fi network with the setup page
    NETWORK_STATE_CONNECTING, // to the saved Wi-Fi network
    NETWORK_STATE_ONLINE,
} network_state_t;

/**
 * @brief Why the stick can't connect to the saved Wi-Fi network.
 */
typedef enum network_problem_e
{
    NETWORK_PROBLEM_NONE,
    NETWORK_PROBLEM_PASSWORD,  // it is probably wrong
    NETWORK_PROBLEM_NOT_FOUND, // there is no network with this name
    NETWORK_PROBLEM_SECURITY,  // the stick doesn't support its security
    NETWORK_PROBLEM_OTHER,
} network_problem_t;

/**
 * @brief Make the names of the stick. Call this first, because other parts show them.
 */
void network_prepare(void);

/**
 * @brief Connect to the saved Wi-Fi network.
 *
 * Opens the setup network if no Wi-Fi network is saved, or if the stick can't connect.
 */
void network_start(void);

/**
 * @brief Get the state of the connection.
 *
 * @return The state
 */
network_state_t network_get_state(void);

/**
 * @brief Get the kind of problem of the last connection.
 *
 * @return The problem, or NETWORK_PROBLEM_NONE if it didn't fail
 */
network_problem_t network_get_problem(void);

/**
 * @brief Get the reason why the last connection failed.
 *
 * @return A message for the user, or NULL if it didn't fail
 */
const char* network_get_error(void);

/**
 * @brief Get the name of the stick on the network.
 *
 * @return For example "netstick-a1b2"
 */
const char* network_get_hostname(void);

/**
 * @brief Save another name for the stick. It is used after the next restart.
 *
 * @param[in] hostname The new name, with only letters, digits and dashes. An empty text goes back
 *                     to the first name, like "netstick-a1b2".
 *
 * @return NULL if it worked, or a message for the user
 */
const char* network_set_hostname(const char* hostname);

/**
 * @brief Get the name of the setup network.
 *
 * @return For example "NetStick-A1B2"
 */
const char* network_get_setup_name(void);

/**
 * @brief Check if a phone is connected to the setup network.
 *
 * @return true if there is one
 */
bool network_has_phone(void);

/**
 * @brief Get the IP address of the stick.
 *
 * @param[out] ip Gets the address, or an empty text if the stick is offline
 * @param[in] size Size of ip. Use NETWORK_IP_SIZE.
 */
void network_get_ip(char* ip, size_t size);

/**
 * @brief Get how strong the Wi-Fi signal is.
 *
 * @return The strength in dBm, from about -90 (weak) to -30 (strong). 0 if the stick is offline.
 */
int network_get_signal_dbm(void);

#endif // NETWORK_H
