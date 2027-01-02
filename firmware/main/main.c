// The firmware starts here. See firmware/README.md for a list of all parts.
#include <esp_app_desc.h>
#include <esp_log.h>
#include <sdkconfig.h>

#include "button.h"
#include "firmware_update.h"
#include "info_file.h"
#include "logs.h"
#include "network.h"
#include "screen.h"
#include "settings.h"
#include "settings_flashed.h"
#include "status_light.h"
#include "storage.h"
#include "sync.h"
#include "web_page.h"

static const char* TAG = "main";

/**
 * @brief Start all parts of the stick. ESP-IDF calls this function after a restart.
 *
 * Most parts start a task: a function that keeps running in the background. So app_main() can end,
 * and the stick keeps working.
 */
void app_main(void)
{
    logs_start();
    ESP_LOGI(
        TAG, "NetStick %s on %s", esp_app_get_description()->version, CONFIG_NETSTICK_BOARD_NAME
    );

    settings_start();
    settings_flashed_use();
    firmware_update_start();
    network_prepare();

    // The stick has the drive now. It cleans up after a power cut, before the machine sees anything.
    storage_start();
    sync_prepare();
    info_file_prepare();

    status_light_start();
    screen_start();
    storage_show_to_machine();

    network_start();
    web_page_start();
    sync_start();
    info_file_start();
    button_start();
}
