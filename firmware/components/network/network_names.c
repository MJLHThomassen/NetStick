#include "network_names.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include <esp_mac.h>
#include <mdns.h>

#define NAME_SIZE 20
#define HTTP_PORT 80

static char s_hostname[NAME_SIZE];
static char s_setup_name[NAME_SIZE];
static bool s_is_announced;

void network_names_start(void)
{
    // The last two bytes of the address are different for every stick.
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA));
    snprintf(s_hostname, sizeof(s_hostname), "netstick-%02x%02x", mac[4], mac[5]);
    snprintf(s_setup_name, sizeof(s_setup_name), "NetStick-%02X%02X", mac[4], mac[5]);
}

const char* network_names_get_hostname(void)
{
    return s_hostname;
}

const char* network_names_get_setup_name(void)
{
    return s_setup_name;
}

void network_names_announce(void)
{
    // mDNS is the system behind names that end with ".local".
    if (s_is_announced || mdns_init() != ESP_OK)
    {
        return;
    }

    mdns_hostname_set(s_hostname);
    mdns_instance_name_set("NetStick");
    mdns_service_add(NULL, "_http", "_tcp", HTTP_PORT, NULL, 0);
    s_is_announced = true;
}
