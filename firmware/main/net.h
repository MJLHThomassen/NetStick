#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef enum {
    NET_SETUP,      // The stick has its own Wi-Fi network with the setup page
    NET_CONNECTING,
    NET_ONLINE,
} net_state_t;

/** Connect to the saved Wi-Fi. Opens the setup network if there is none or it can't connect. */
void net_start(void);

net_state_t net_state(void);

/** @return Why the last connection failed, or NULL if it didn't */
const char *net_error(void);

/** @return Name of the stick on the network, for example "netstick-a1b2" */
const char *net_hostname(void);

/** Get the IP address as text. It is empty when the stick is offline. */
void net_ip(char *ip, size_t size);

typedef struct {
    char ssid[33];
    int rssi;
    bool open;
} net_network_t;

/**
 * Search for Wi-Fi networks. The strongest comes first.
 * @return Number of networks
 */
int net_scan(net_network_t *list, int max);
