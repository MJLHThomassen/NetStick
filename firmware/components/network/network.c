// Keeps the state of the network, and switches between the saved Wi-Fi and the setup network.
// Based on Embroidery Connect, see THIRD-PARTY-NOTICES.md.
#include "network.h"

#include <esp_event.h>
#include <esp_netif.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "network_internal.h"
#include "network_names.h"
#include "network_setup_wifi.h"
#include "network_watch.h"
#include "network_wifi.h"

static volatile network_state_t s_state = NETWORK_STATE_CONNECTING;

// Makes sure that two tasks don't change the state at the same time.
static SemaphoreHandle_t s_lock;

void network_prepare(void)
{
    network_names_start();
}

void network_start(void)
{
    s_lock = xSemaphoreCreateMutex();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    network_setup_wifi_start();
    network_wifi_start();

    if (!network_wifi_is_saved())
    {
        network_open_setup();
    }

    network_watch_start();
}

void network_open_setup(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);

    if (s_state == NETWORK_STATE_CONNECTING && network_setup_wifi_open())
    {
        s_state = NETWORK_STATE_SETUP;
    }

    xSemaphoreGive(s_lock);
}

void network_handle_connected(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);

    network_state_t old_state = s_state;
    s_state = NETWORK_STATE_ONLINE;

    if (old_state == NETWORK_STATE_SETUP)
    {
        network_setup_wifi_close();
    }

    network_names_announce();

    xSemaphoreGive(s_lock);
}

void network_handle_disconnected(void)
{
    if (s_state == NETWORK_STATE_ONLINE)
    {
        s_state = NETWORK_STATE_CONNECTING;
    }
}

network_state_t network_get_state(void)
{
    return s_state;
}

network_problem_t network_get_problem(void)
{
    return network_wifi_get_problem();
}

const char* network_get_error(void)
{
    return network_wifi_get_error();
}

const char* network_get_hostname(void)
{
    return network_names_get_hostname();
}

const char* network_set_hostname(const char* hostname)
{
    return network_names_save_hostname(hostname);
}

const char* network_get_setup_name(void)
{
    return network_names_get_setup_name();
}

bool network_has_phone(void)
{
    return s_state == NETWORK_STATE_SETUP && network_setup_wifi_is_used();
}

void network_get_ip(char* ip, size_t size)
{
    ip[0] = '\0';

    if (s_state == NETWORK_STATE_ONLINE)
    {
        network_wifi_get_ip(ip, size);
    }
}

int network_get_signal_dbm(void)
{
    return s_state == NETWORK_STATE_ONLINE ? network_wifi_get_signal_dbm() : 0;
}
