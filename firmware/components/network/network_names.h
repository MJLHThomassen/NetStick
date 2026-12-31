#ifndef NETWORK_NAMES_H
#define NETWORK_NAMES_H

/**
 * @brief Make the names of this stick from the unique address of the chip.
 *
 * If the user chose another hostname, that one is used.
 */
void network_names_start(void);

/**
 * @brief Get the name of the stick on the network.
 *
 * @return For example "netstick-a1b2"
 */
const char* network_names_get_hostname(void);

/**
 * @brief Check and save another hostname. It is used after the next restart.
 *
 * @param[in] hostname The new name, or an empty text for the first name
 *
 * @return NULL if it worked, or a message for the user
 */
const char* network_names_save_hostname(const char* hostname);

/**
 * @brief Get the name of the setup network.
 *
 * @return For example "NetStick-A1B2"
 */
const char* network_names_get_setup_name(void);

/**
 * @brief Make http://<hostname>.local work on the network.
 */
void network_names_announce(void);

#endif // NETWORK_NAMES_H
