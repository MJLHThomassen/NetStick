#include "network_watch.h"

#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "network.h"
#include "network_internal.h"
#include "network_setup_wifi.h"
#include "network_wifi.h"

#define TASK_STACK_SIZE   3072
#define TASK_PRIORITY     3
#define CONNECT_TIMEOUT_S 20
#define RETRY_S           60

/**
 * @brief Check the connection. This is called every second.
 *
 * @param[in] seconds How long the stick is waiting now
 *
 * @return The new number of seconds
 */
static int check_connection(int seconds)
{
    network_state_t state = network_get_state();

    if (state == NETWORK_STATE_ONLINE || !network_wifi_is_saved())
    {
        return 0;
    }

    if (state == NETWORK_STATE_CONNECTING)
    {
        if (seconds < CONNECT_TIMEOUT_S)
        {
            return seconds;
        }

        network_open_setup();
        return 0;
    }

    // The setup network is open. Connecting disturbs it, so don't do that while it is used.
    if (network_setup_wifi_is_used())
    {
        return 0;
    }

    if (seconds < RETRY_S)
    {
        return seconds;
    }

    esp_wifi_connect();
    return 0;
}

static void network_watch_task(void* argument)
{
    int seconds = 0;

    for (;;)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
        seconds = check_connection(seconds + 1);
    }
}

void network_watch_start(void)
{
    xTaskCreate(network_watch_task, "network_watch", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
}
