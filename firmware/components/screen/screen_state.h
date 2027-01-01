#ifndef SCREEN_STATE_H
#define SCREEN_STATE_H

#include <stdbool.h>
#include <stdint.h>

#include "network.h"
#include "screen_files.h"
#include "settings.h"
#include "sync.h"

#define SCREEN_STATE_CONFLICT_SIZE 256

/**
 * @brief Everything that the screen can show. The drawing code only uses this, so it doesn't have
 *        to know the other parts of the stick.
 */
typedef struct screen_state_s
{
    bool is_machine_connected;

    // Wi-Fi
    network_state_t network;
    network_problem_t network_problem;
    bool has_wifi;   // the user has chosen a network
    bool was_online; // since the stick started
    char wifi_name[SETTINGS_WIFI_NAME_SIZE];
    char hostname[SETTINGS_HOSTNAME_SIZE];
    char setup_name[SETTINGS_WIFI_NAME_SIZE]; // of the setup network
    bool has_phone;                           // on the setup network
    char ip[NETWORK_IP_SIZE];
    int signal_dbm;

    // Server
    sync_state_t sync;
    char server[SETTINGS_SERVER_SIZE]; // without "http://"
    char stick_name[SETTINGS_STICK_NAME_SIZE];
    int seconds_since_sync;                    // or -1
    char conflict[SCREEN_STATE_CONFLICT_SIZE]; // a file that was not synced, or ""

    // Drive
    bool is_drive_ok;
    bool is_drive_taken; // the stick changes the files now
    bool is_drive_full;
    uint64_t total_bytes;
    uint64_t free_bytes;
    int downloaded_count;
    int download_count; // or 0
    screen_files_t files;

    // Firmware
    bool is_firmware_available; // the user can install new firmware
    bool is_firmware_loading;   // the stick downloads new firmware
    bool is_firmware_waiting;   // new firmware is ready, but the machine uses the drive
    bool is_firmware_busy;      // the stick starts or checks new firmware
    int firmware_percent;       // how much is downloaded
    char firmware_version[SETTINGS_FIRMWARE_VERSION_SIZE]; // of the new firmware
} screen_state_t;

/**
 * @brief Read the state of the stick.
 *
 * @param[in,out] state Gets the state. It has to be the same one every time.
 */
void screen_state_read(screen_state_t* state);

/**
 * @brief Check if new files or new firmware can't be used yet.
 *
 * @return true if the screen should show why
 */
bool screen_state_has_problem(const screen_state_t* state);

#endif // SCREEN_STATE_H
