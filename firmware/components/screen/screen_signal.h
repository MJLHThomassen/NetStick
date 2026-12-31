#ifndef SCREEN_SIGNAL_H
#define SCREEN_SIGNAL_H

/**
 * @brief Get how many arcs of the Wi-Fi icon fit a signal. The stick's page has the same limits.
 *
 * @param[in] signal_dbm The strength in dBm. Closer to 0 is stronger.
 *
 * @return 1 for a weak, 2 for a fair and 3 for a good signal
 */
int screen_signal_get_arcs(int signal_dbm);

#endif // SCREEN_SIGNAL_H
