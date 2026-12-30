#include "usb_drive.h"

#include <esp_log.h>
#include <esp_private/usb_phy.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <tusb.h>

#define TASK_STACK_SIZE 4096
#define TASK_PRIORITY   5
#define TASK_CORE       1

static const char* TAG = "usb_drive";

static bool s_started;

/**
 * @brief Connect the USB pins of the chip to its USB controller.
 */
static void start_pins(void)
{
    const usb_phy_config_t config = {
        .controller = USB_PHY_CTRL_OTG,
        .target = USB_PHY_TARGET_INT,
        .otg_mode = USB_OTG_MODE_DEVICE,
        .otg_speed = USB_PHY_SPEED_FULL,
    };

    usb_phy_handle_t phy;
    ESP_ERROR_CHECK(usb_new_phy(&config, &phy));
}

/**
 * @brief Let TinyUSB answer the machine. TinyUSB calls the functions in usb_drive_requests.c.
 */
static void usb_drive_task(void* argument)
{
    const tusb_rhport_init_t port = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_FULL,
    };

    if (!tusb_rhport_init(0, &port))
    {
        ESP_LOGE(TAG, "can't start USB");
        vTaskDelete(NULL);
    }

    for (;;)
    {
        tud_task();
    }
}

void usb_drive_start(void)
{
    start_pins();
    xTaskCreatePinnedToCore(
        usb_drive_task, "usb_drive", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL, TASK_CORE
    );
    s_started = true;
}

bool usb_drive_is_connected(void)
{
    return s_started && tud_mounted();
}

void usb_drive_disconnect(void)
{
    tud_disconnect();
}

void usb_drive_connect(void)
{
    tud_connect();
}
