// "Access point" (AP) is the Wi-Fi name for a device that has its own network.
#include "network_setup_wifi.h"

#include <string.h>

#include <esp_log.h>
#include <esp_netif.h>
#include <esp_wifi.h>

#include "network_dns.h"
#include "network_names.h"
#include "network_wifi.h"

#define CHANNEL    1
#define MAX_PHONES 4

static const char* TAG = "network_setup_wifi";

void network_setup_wifi_start(void)
{
    esp_netif_create_default_wifi_ap();
}

bool network_setup_wifi_open(void)
{
    const char* name = network_names_get_setup_name();

    wifi_config_t config = {
        .ap = {
            .ssid_len = (uint8_t)strlen(name),
            .channel = CHANNEL,
            .max_connection = MAX_PHONES,
            .authmode = WIFI_AUTH_OPEN,
        },
    };
    memcpy(config.ap.ssid, name, strlen(name));

    // APSTA: have an own network, and try to connect to the saved network at the same time.
    if (esp_wifi_set_mode(WIFI_MODE_APSTA) != ESP_OK ||
        esp_wifi_set_config(WIFI_IF_AP, &config) != ESP_OK)
    {
        ESP_LOGE(TAG, "can't open the setup network");
        return false;
    }

    network_wifi_limit_power();
    network_dns_start();
    ESP_LOGI(TAG, "setup network \"%s\" is open", name);
    return true;
}

void network_setup_wifi_close(void)
{
    esp_wifi_set_mode(WIFI_MODE_STA);
    network_wifi_limit_power();
}

bool network_setup_wifi_is_used(void)
{
    wifi_sta_list_t phones;
    return esp_wifi_ap_get_sta_list(&phones) == ESP_OK && phones.num > 0;
}
