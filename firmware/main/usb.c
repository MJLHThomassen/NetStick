// Starts USB and tells the machine that this is a USB drive.
#include "usb.h"

#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_mac.h"
#include "esp_private/usb_phy.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tusb.h"

#define DRIVE_OUT 0x01
#define DRIVE_IN  0x81

static const tusb_desc_device_t s_device = {
    .bLength = sizeof s_device,
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = 0x303A,  // Espressif
    .idProduct = 0x4002, // their number for a USB drive
    .bcdDevice = 0x0100,
    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 3,
    .bNumConfigurations = 1,
};

static const uint8_t s_configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, TUD_CONFIG_DESC_LEN + TUD_MSC_DESC_LEN, 0, 100),
    TUD_MSC_DESCRIPTOR(0, 2, DRIVE_OUT, DRIVE_IN, 64),
};

uint8_t const *tud_descriptor_device_cb(void)
{
    return (const uint8_t *)&s_device;
}

uint8_t const *tud_descriptor_configuration_cb(uint8_t index)
{
    return s_configuration;
}

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t language)
{
    static uint16_t answer[32];
    char text[20] = "NetStick";
    size_t length;
    if (index == 0) {
        answer[1] = 0x0409; // English
        length = 1;
    } else if (index <= 3) {
        if (index == 3) {
            // Every stick needs its own serial number, or a PC mixes them up.
            uint8_t mac[6] = {0};
            esp_read_mac(mac, ESP_MAC_BASE);
            snprintf(text, sizeof text, "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        }
        length = strlen(text);
        for (size_t i = 0; i < length; i++) {
            answer[i + 1] = (uint8_t)text[i];
        }
    } else {
        return NULL;
    }
    answer[0] = (uint16_t)(TUSB_DESC_STRING << 8 | (2 * length + 2));
    return answer;
}

static void usb_task(void *arg)
{
    const tusb_rhport_init_t port = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL};
    if (!tusb_rhport_init(0, &port)) {
        ESP_LOGE("usb", "can't start USB");
        vTaskDelete(NULL);
    }
    for (;;) {
        tud_task();
    }
}

void usb_start(void)
{
    const usb_phy_config_t config = {
        .controller = USB_PHY_CTRL_OTG,
        .target = USB_PHY_TARGET_INT,
        .otg_mode = USB_OTG_MODE_DEVICE,
        .otg_speed = USB_PHY_SPEED_FULL,
    };
    usb_phy_handle_t phy;
    ESP_ERROR_CHECK(usb_new_phy(&config, &phy));
    xTaskCreatePinnedToCore(usb_task, "usb", 4096, NULL, 5, NULL, 1);
}
