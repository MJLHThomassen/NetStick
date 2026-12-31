#include "button.h"

#include <esp_log.h>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "settings.h"
#include "status_light.h"
#include "storage.h"
#include "sync.h"
#include "web_page.h"

#define TASK_STACK_SIZE 3072
#define TASK_PRIORITY   5

#define BUTTON_PIN    GPIO_NUM_0 // the BOOT button, the same on every ESP32-S3 board
#define STEP_MS       50
#define LONG_PRESS_MS 1500 // from here on it is not a short press anymore
#define FORGET_MS     5000

static const char* TAG = "button";

static void start_pin(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << BUTTON_PIN,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, // the pin is 1, until the button connects it to 0
    };
    ESP_ERROR_CHECK(gpio_config(&config));
}

static bool is_pressed(void)
{
    return gpio_get_level(BUTTON_PIN) == 0;
}

/**
 * @brief Forget the Wi-Fi network and the browsers with access, and restart.
 *
 * The files and the pairing are kept.
 */
static void forget_wifi(void)
{
    ESP_LOGW(TAG, "forgetting Wi-Fi");
    settings_remove(SETTINGS_KEY_WIFI_NAME);
    settings_remove(SETTINGS_KEY_WIFI_PASSWORD);
    settings_remove(SETTINGS_KEY_ACCESS_KEY);
    storage_restart_when_safe();
}

static void handle_short_press(void)
{
    web_page_allow_access();
    web_page_allow_pairing();
    sync_run_now();
}

static void button_task(void* argument)
{
    int held_ms = 0;

    for (;;)
    {
        vTaskDelay(pdMS_TO_TICKS(STEP_MS));

        if (is_pressed())
        {
            held_ms += STEP_MS;
            status_light_set_button_held(held_ms >= LONG_PRESS_MS);

            if (held_ms >= FORGET_MS)
            {
                forget_wifi();
            }
        }
        else
        {
            bool was_short_press = held_ms > 0 && held_ms < LONG_PRESS_MS;
            if (was_short_press)
            {
                handle_short_press();
            }

            held_ms = 0;
            status_light_set_button_held(false);
        }
    }
}

void button_start(void)
{
    start_pin();
    xTaskCreate(button_task, "button", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
}
