idf_component_register(
    SRCS
        "network.c"
        "network_dns.c"
        "network_names.c"
        "network_scan.c"
        "network_setup_wifi.c"
        "network_watch.c"
        "network_wifi.c"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        esp_event
        esp_hw_support
        esp_netif
        esp_wifi
        lwip
        mdns
        settings
)
