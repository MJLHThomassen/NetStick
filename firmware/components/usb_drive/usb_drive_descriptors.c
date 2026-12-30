// Tells the machine what kind of USB device this is.
//
// The machine asks for "descriptors" when the stick is plugged in. These are small blocks of bytes
// with a fixed layout from the USB standard. TinyUSB calls the functions in this file to get them.
#include <stdio.h>
#include <string.h>

#include <esp_mac.h>
#include <tusb.h>

#define ENDPOINT_OUT         0x01 // data from the machine to the stick
#define ENDPOINT_IN          0x81 // data from the stick to the machine
#define ENDPOINT_SIZE        64
#define MAX_POWER_MA         100
#define LANGUAGE_ENGLISH     0x0409
#define MAX_TEXT_LENGTH      31
#define SERIAL_NUMBER_LENGTH 12

/**
 * @brief Numbers of the texts that the machine can ask for.
 */
typedef enum text_index_e
{
    TEXT_LANGUAGE = 0,
    TEXT_MANUFACTURER = 1,
    TEXT_PRODUCT = 2,
    TEXT_SERIAL_NUMBER = 3,
} text_index_t;

static const tusb_desc_device_t s_device_descriptor = {
    .bLength = sizeof(s_device_descriptor),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200, // USB 2.0
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = 0x303A,  // Espressif
    .idProduct = 0x4002, // Espressif's number for a USB drive
    .bcdDevice = 0x0100, // version 1.0
    .iManufacturer = TEXT_MANUFACTURER,
    .iProduct = TEXT_PRODUCT,
    .iSerialNumber = TEXT_SERIAL_NUMBER,
    .bNumConfigurations = 1,
};

// MSC (mass storage class) is the USB name for a drive.
static const uint8_t s_configuration_descriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, TUD_CONFIG_DESC_LEN + TUD_MSC_DESC_LEN, 0, MAX_POWER_MA),
    TUD_MSC_DESCRIPTOR(0, TEXT_PRODUCT, ENDPOINT_OUT, ENDPOINT_IN, ENDPOINT_SIZE),
};

/**
 * @brief Make a serial number from the chip's unique address.
 *
 * Every stick needs its own serial number, or a PC mixes them up.
 */
static void get_serial_number(char* text, size_t size)
{
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_BASE);
    snprintf(
        text, size, "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]
    );
}

const uint8_t* tud_descriptor_device_cb(void)
{
    return (const uint8_t*)&s_device_descriptor;
}

const uint8_t* tud_descriptor_configuration_cb(uint8_t index)
{
    return s_configuration_descriptor;
}

const uint16_t* tud_descriptor_string_cb(uint8_t index, uint16_t language)
{
    // The first item has the type and the size. The text comes after it, with 2 bytes per letter.
    static uint16_t descriptor[1 + MAX_TEXT_LENGTH];
    char text[SERIAL_NUMBER_LENGTH + 1] = "NetStick";
    size_t length;

    switch (index)
    {
        case TEXT_LANGUAGE:
            descriptor[1] = LANGUAGE_ENGLISH;
            length = 1;
            break;

        case TEXT_SERIAL_NUMBER:
            get_serial_number(text, sizeof(text));
            length = strlen(text);
            break;

        case TEXT_MANUFACTURER:
        case TEXT_PRODUCT:
            length = strlen(text);
            break;

        default:
            return NULL;
    }

    if (index != TEXT_LANGUAGE)
    {
        for (size_t i = 0; i < length; i++)
        {
            descriptor[1 + i] = (uint8_t)text[i];
        }
    }

    size_t size = sizeof(uint16_t) * (1 + length);
    descriptor[0] = (uint16_t)((TUSB_DESC_STRING << 8) | size);
    return descriptor;
}
