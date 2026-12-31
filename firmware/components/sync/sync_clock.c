#include "sync_clock.h"

#include <stdbool.h>

#include <esp_log.h>
#include <esp_netif_sntp.h>

#define TIME_SERVER "pool.ntp.org"

static const char* TAG = "sync_clock";

static bool s_is_started;

void sync_clock_start(void)
{
    if (s_is_started)
    {
        return;
    }

    const esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG(TIME_SERVER);
    esp_err_t result = esp_netif_sntp_init(&config);
    s_is_started = result == ESP_OK;
    if (!s_is_started)
    {
        ESP_LOGW(TAG, "can't get the time: %s", esp_err_to_name(result));
    }
}

void sync_clock_stop(void)
{
    if (s_is_started)
    {
        esp_netif_sntp_deinit();
        s_is_started = false;
    }
}
