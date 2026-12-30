#ifndef NETWORK_SCAN_H
#define NETWORK_SCAN_H

#include <stdbool.h>

/**
 * @brief A Wi-Fi network that was found.
 */
typedef struct network_scan_result_s
{
    char name[33];
    int signal_dbm; // the signal strength. It is negative, and closer to 0 is stronger.
    bool is_open;   // it has no password
} network_scan_result_t;

/**
 * @brief Search for Wi-Fi networks. The strongest comes first.
 *
 * @param[out] results Gets the networks
 * @param[in] max_results Room in results
 *
 * @return The number of networks
 */
int network_scan_run(network_scan_result_t* results, int max_results);

#endif // NETWORK_SCAN_H
