#include "info_file_text.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <esp_app_desc.h>
#include <esp_mac.h>
#include <sdkconfig.h>

#include "drive.h"
#include "network.h"
#include "settings.h"

// Older versions of Notepad need both characters at the end of a line.
#define LINE_END "\r\n"

#define MAC_SIZE       6
#define DRIVE_SIZE     40
#define BYTES_PER_MB   (1024.0F * 1024.0F)
#define MB_PER_GB      1024.0F
#define MAX_MB_TO_SHOW 999.5F // larger drives are shown in GB

/**
 * @brief Write the type and size of the drive, like "SD card, 29.7 GB".
 */
static void write_drive(char drive[DRIVE_SIZE])
{
    float size =
        (float)drive_get_real_sector_count() * (float)drive_get_sector_size() / BYTES_PER_MB;
    const char* unit = "MB";

    if (size > MAX_MB_TO_SHOW)
    {
        size /= MB_PER_GB;
        unit = "GB";
    }

    snprintf(drive, DRIVE_SIZE, "%s, %.1f %s", drive_get_name(), size, unit);
}

/**
 * @brief Write the lines about the stick itself.
 *
 * @return The length of the text
 */
static int write_device(char* text, size_t size)
{
    char name[SETTINGS_STICK_NAME_SIZE];
    bool has_name = settings_read(SETTINGS_KEY_STICK_NAME, name, sizeof(name));

    char drive[DRIVE_SIZE];
    write_drive(drive);

    uint8_t mac[MAC_SIZE] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);

    return snprintf(
        text,
        size,
        "Name:         %s" LINE_END "Firmware:     %s" LINE_END "Board:        %s" LINE_END
        "Drive:        %s" LINE_END "MAC address:  %02X:%02X:%02X:%02X:%02X:%02X" LINE_END,
        has_name ? name : "NetStick",
        esp_app_get_description()->version,
        CONFIG_NETSTICK_BOARD_NAME,
        drive,
        mac[0],
        mac[1],
        mac[2],
        mac[3],
        mac[4],
        mac[5]
    );
}

/**
 * @brief Get the IP address. Without Wi-Fi this is the last one, because it is mostly the same.
 */
static void read_ip(char ip[NETWORK_IP_SIZE])
{
    bool is_known = settings_read(SETTINGS_KEY_LAST_IP, ip, NETWORK_IP_SIZE);

    if (network_get_state() == NETWORK_STATE_ONLINE)
    {
        char new_ip[NETWORK_IP_SIZE];
        network_get_ip(new_ip, sizeof(new_ip));
        if (new_ip[0] != '\0' && strcmp(new_ip, ip) != 0)
        {
            settings_save(SETTINGS_KEY_LAST_IP, new_ip);
            strlcpy(ip, new_ip, NETWORK_IP_SIZE);
        }
    }
    else if (!is_known)
    {
        strlcpy(ip, "Not known yet", NETWORK_IP_SIZE);
    }
}

/**
 * @brief Write the lines about the Wi-Fi and the server.
 */
static void write_connections(char* text, size_t size)
{
    char wifi_name[SETTINGS_WIFI_NAME_SIZE];
    if (!settings_read(SETTINGS_KEY_WIFI_NAME, wifi_name, sizeof(wifi_name)))
    {
        snprintf(
            text,
            size,
            LINE_END "The stick has no Wi-Fi yet. Connect your phone to the network %s," LINE_END
                     "and open http://192.168.4.1" LINE_END,
            network_get_setup_name()
        );
        return;
    }

    char ip[NETWORK_IP_SIZE];
    read_ip(ip);

    char server[SETTINGS_SERVER_SIZE];
    bool has_server = settings_read(SETTINGS_KEY_SERVER, server, sizeof(server));

    snprintf(
        text,
        size,
        "Wi-Fi:        %s" LINE_END "Web page:     http://%s.local" LINE_END
        "IP address:   %s" LINE_END "Server:       %s" LINE_END,
        wifi_name,
        network_get_hostname(),
        ip,
        has_server ? server : "No server connected"
    );
}

void info_file_text_write(char text[INFO_FILE_TEXT_SIZE])
{
    int length = snprintf(text, INFO_FILE_TEXT_SIZE, INFO_FILE_TITLE LINE_END LINE_END);
    length += write_device(&text[length], INFO_FILE_TEXT_SIZE - (size_t)length);
    write_connections(&text[length], INFO_FILE_TEXT_SIZE - (size_t)length);
}
