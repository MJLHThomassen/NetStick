#include "driver/gpio.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led.h"
#include "net.h"
#include "sdkconfig.h"
#include "settings.h"
#include "storage.h"
#include "sync.h"
#include "web.h"

static const char *TAG = "main";

#define BUTTON     GPIO_NUM_0 // BOOT button, the same on every ESP32-S3 board
#define STEP_MS    50
#define FORGET_MS  5000

#if !CONFIG_NETSTICK_BOARD_QEMU
/** Forget the Wi-Fi network. The files and the pairing are kept. */
static void forget_wifi(void)
{
    ESP_LOGW(TAG, "forgetting Wi-Fi");
    settings_set(SET_SSID, NULL);
    settings_set(SET_PASS, NULL);
    while (storage_taken()) {
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    esp_restart();
}

/** Press to sync now and allow pairing. Hold for 5 seconds to forget the Wi-Fi network. */
static void button_task(void *arg)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << BUTTON, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    gpio_config(&config);
    int held = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(STEP_MS));
        if (gpio_get_level(BUTTON) == 0) {
            held += STEP_MS;
            led_set_held(held >= 1500);
            if (held >= FORGET_MS) {
                forget_wifi();
            }
            continue;
        }
        if (held > 0 && held < 1500) {
            web_allow_pairing();
            sync_now();
        }
        held = 0;
        led_set_held(false);
    }
}
#endif

void app_main(void)
{
    ESP_LOGI(TAG, "NetStick %s on %s", esp_app_get_description()->version, CONFIG_NETSTICK_BOARD_NAME);
    settings_init();
    storage_init();
    sync_init(); // reads its list while the machine can't use the drive yet
    led_start();
    storage_start_usb();
    net_start();
    web_start();
    sync_start();
#if !CONFIG_NETSTICK_BOARD_QEMU
    xTaskCreate(button_task, "button", 3072, NULL, 5, NULL);
#endif
}
