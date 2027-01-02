// "Station" (STA) is the Wi-Fi name for a device that connects to a network, like this stick.
#include "network_wifi.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <esp_event.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <sdkconfig.h>

#include "network.h"
#include "network_internal.h"
#include "network_names.h"
#include "settings.h"

#define NO_ERROR 0

static const char* TAG = "network_wifi";

static esp_netif_t* s_interface;
static bool s_is_saved;
static volatile bool s_is_paused;
static volatile uint8_t s_last_error = NO_ERROR; // a WIFI_REASON_ number from ESP-IDF

// ---- Events. ESP-IDF calls these functions when something happens with the Wi-Fi.

static void handle_started(void* argument, esp_event_base_t base, int32_t id, void* data)
{
    if (s_is_saved)
    {
        network_wifi_connect();
    }
}

/**
 * @brief Get a short text for the most common reasons. The others only have a number in the log.
 */
static const char* get_reason_text(uint8_t reason)
{
    switch (reason)
    {
        case WIFI_REASON_CLASS2_FRAME_FROM_NONAUTH_STA:
        case WIFI_REASON_CLASS3_FRAME_FROM_NONASSOC_STA:
            return "the router had already dropped the stick";
        case WIFI_REASON_MISSING_ACKS:
            return "the router couldn't hear the stick well";
        case WIFI_REASON_BEACON_TIMEOUT:
            return "the stick couldn't hear the router anymore";
        case WIFI_REASON_NO_AP_FOUND:
            return "the network was not found";
        default:
            return "other reason";
    }
}

static void log_disconnected(const wifi_event_sta_disconnected_t* event)
{
    const char* text = get_reason_text(event->reason);

    if (network_get_state() == NETWORK_STATE_ONLINE)
    {
        ESP_LOGW(TAG, "lost the Wi-Fi: %s (%d), %d dBm", text, event->reason, event->rssi);
    }
    else
    {
        // No signal strength here. Then the same line is not repeated in the Logs tab.
        ESP_LOGW(TAG, "can't connect to the Wi-Fi: %s (%d)", text, event->reason);
    }
}

static void handle_disconnected(void* argument, esp_event_base_t base, int32_t id, void* data)
{
    const wifi_event_sta_disconnected_t* event = data;
    log_disconnected(event);

    // These two come after the real reason, so ignore them.
    if (event->reason != WIFI_REASON_CONNECTION_FAIL && event->reason != WIFI_REASON_ASSOC_LEAVE)
    {
        s_last_error = event->reason;
    }

    network_handle_disconnected();

    // Connecting disturbs the setup network. While that is open, network_watch.c does it less often.
    bool is_setup_open = network_get_state() == NETWORK_STATE_SETUP;
    if (s_is_saved && !s_is_paused && !is_setup_open)
    {
        network_wifi_connect();
    }
}

static void handle_got_ip(void* argument, esp_event_base_t base, int32_t id, void* data)
{
    const ip_event_got_ip_t* event = data;
    ESP_LOGI(
        TAG,
        "online, http://%s.local or http://" IPSTR ", %d dBm",
        network_names_get_hostname(),
        IP2STR(&event->ip_info.ip),
        network_wifi_get_signal_dbm()
    );

    s_last_error = NO_ERROR;
    network_handle_connected();
}

static void register_events(void)
{
    ESP_ERROR_CHECK(
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_START, handle_started, NULL)
    );
    ESP_ERROR_CHECK(esp_event_handler_register(
        WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, handle_disconnected, NULL
    ));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, handle_got_ip, NULL));
}

// ---- Start

/**
 * @brief Give the saved name and password to ESP-IDF.
 */
static void load_saved_network(void)
{
    char name[SETTINGS_WIFI_NAME_SIZE];
    char password[SETTINGS_WIFI_PASSWORD_SIZE];

    s_is_saved = settings_read(SETTINGS_KEY_WIFI_NAME, name, sizeof(name));
    if (!s_is_saved)
    {
        return;
    }

    settings_read(SETTINGS_KEY_WIFI_PASSWORD, password, sizeof(password));

    // The longest name and password fill the whole field, without a '\0' at the end.
    wifi_config_t config = {0};
    memcpy(config.sta.ssid, name, strlen(name));
    memcpy(config.sta.password, password, strlen(password));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &config));
}

void network_wifi_start(void)
{
    s_interface = esp_netif_create_default_wifi_sta();
    esp_netif_set_hostname(s_interface, network_names_get_hostname());

    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&config));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM)); // we save the network ourselves
    register_events();

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    load_saved_network();
    ESP_ERROR_CHECK(esp_wifi_start());
    network_wifi_limit_power();

    // Normally the radio sleeps between messages to save a battery. Some routers then think that the
    // stick is gone. The stick has no battery, so keep the radio on.
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
}

// ---- Use

bool network_wifi_is_saved(void)
{
    return s_is_saved;
}

void network_wifi_connect(void)
{
    esp_wifi_connect();
}

void network_wifi_pause(void)
{
    s_is_paused = true;

    if (s_is_saved)
    {
        esp_wifi_disconnect();
    }
}

void network_wifi_resume(void)
{
    s_is_paused = false;
}

void network_wifi_limit_power(void)
{
    esp_wifi_set_max_tx_power(CONFIG_NETSTICK_WIFI_POWER);
}

network_problem_t network_wifi_get_problem(void)
{
    switch (s_last_error)
    {
        case NO_ERROR:
            return NETWORK_PROBLEM_NONE;

        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_MIC_FAILURE:
        case WIFI_REASON_AUTH_FAIL:
            return NETWORK_PROBLEM_PASSWORD;

        case WIFI_REASON_NO_AP_FOUND:
            return NETWORK_PROBLEM_NOT_FOUND;

        case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
        case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
            return NETWORK_PROBLEM_SECURITY;

        default:
            return NETWORK_PROBLEM_OTHER;
    }
}

const char* network_wifi_get_error(void)
{
    switch (network_wifi_get_problem())
    {
        case NETWORK_PROBLEM_NONE:
            return NULL;

        case NETWORK_PROBLEM_PASSWORD:
            return "The Wi-Fi password is probably wrong.";

        case NETWORK_PROBLEM_NOT_FOUND:
            return "The Wi-Fi network was not found. It has to be a 2.4 GHz network.";

        case NETWORK_PROBLEM_SECURITY:
            return "The stick doesn't support the security of this Wi-Fi network. "
                   "Use WPA2 or WPA3.";

        default:
            return "The stick can't connect to the Wi-Fi network.";
    }
}

void network_wifi_get_ip(char* ip, size_t size)
{
    esp_netif_ip_info_t info;

    if (esp_netif_get_ip_info(s_interface, &info) == ESP_OK)
    {
        snprintf(ip, size, IPSTR, IP2STR(&info.ip));
    }
}

int network_wifi_get_signal_dbm(void)
{
    int signal_dbm;
    return esp_wifi_sta_get_rssi(&signal_dbm) == ESP_OK ? signal_dbm : 0;
}
