#include "firmware_update.h"

#include <stdio.h>
#include <string.h>

#include <esp_app_desc.h>
#include <esp_log.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <sdkconfig.h>

#include "network.h"
#include "storage.h"
#include "usb_drive.h"

#define US_PER_SECOND   1000000LL
#define TASK_STACK_SIZE 4096
#define TASK_PRIORITY   5
#define MAX_CHECK_S     180
#define CHECK_STEP_MS   500
#define IDLE_MS         (CONFIG_NETSTICK_IDLE_SECONDS * 1000)

// SETTINGS_KEY_FIRMWARE_STATE has one of these texts.
#define STATE_READY   "ready"
#define STATE_STARTED "started" // the stick restarted with the new firmware

static const char* TAG = "firmware_update";

static volatile firmware_update_state_t s_state = FIRMWARE_UPDATE_NONE;
static volatile bool s_is_restarting;

// ---- Check the new firmware

/**
 * @brief Check if this firmware runs for the first time, and still has to prove that it works.
 */
static bool is_running_on_trial(void)
{
    esp_ota_img_states_t state;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
           state == ESP_OTA_IMG_PENDING_VERIFY;
}

static const char* find_problem(void)
{
    if (!storage_is_ok())
    {
        return "The new firmware can't read the drive.";
    }

    if (network_get_state() != NETWORK_STATE_ONLINE)
    {
        return "The new firmware can't connect to the Wi-Fi.";
    }

    return "The new firmware can't reach the server or GitHub.";
}

static void go_back(void)
{
    const char* problem = find_problem();
    ESP_LOGE(TAG, "%s Going back to the old version.", problem);
    settings_save(SETTINGS_KEY_FIRMWARE_ERROR, problem);

    // A restart disconnects the drive, so don't do it while the machine uses it.
    while (storage_is_taken() || usb_drive_get_idle_ms() < IDLE_MS)
    {
        vTaskDelay(pdMS_TO_TICKS(CHECK_STEP_MS));
    }

    esp_ota_mark_app_invalid_rollback_and_reboot();
    esp_restart(); // only if the line above didn't work
}

/**
 * @brief Wait until firmware_update_confirm() is called, or go back if that takes too long.
 */
static void check_task(void* argument)
{
    const int64_t give_up_at_us = esp_timer_get_time() + MAX_CHECK_S * US_PER_SECOND;

    while (s_state == FIRMWARE_UPDATE_CHECKING)
    {
        if (esp_timer_get_time() > give_up_at_us)
        {
            go_back();
        }

        vTaskDelay(pdMS_TO_TICKS(CHECK_STEP_MS));
    }

    vTaskDelete(NULL);
}

static void start_check(void)
{
    s_state = FIRMWARE_UPDATE_CHECKING;
    xTaskCreate(check_task, "firmware_check", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
}

// ---- Functions for other components

void firmware_update_start(void)
{
    char state[SETTINGS_FIRMWARE_STATE_SIZE];
    char version[SETTINGS_FIRMWARE_VERSION_SIZE];
    settings_read(SETTINGS_KEY_FIRMWARE_STATE, state, sizeof(state));
    settings_read(SETTINGS_KEY_FIRMWARE_VERSION, version, sizeof(version));

    if (is_running_on_trial())
    {
        start_check();
        return;
    }

    bool is_new_version = strcmp(version, esp_app_get_description()->version) == 0;
    if (is_new_version)
    {
        firmware_update_clear(); // it was already checked, or it was installed with the cable
    }
    else if (strcmp(state, STATE_STARTED) == 0)
    {
        s_state = FIRMWARE_UPDATE_FAILED;
    }
    else if (strcmp(state, STATE_READY) == 0)
    {
        s_state = FIRMWARE_UPDATE_READY;
    }
}

firmware_update_state_t firmware_update_get_state(void)
{
    return s_state;
}

bool firmware_update_is_busy(void)
{
    return s_is_restarting || s_state == FIRMWARE_UPDATE_CHECKING;
}

void firmware_update_get_version(char* version)
{
    settings_read(SETTINGS_KEY_FIRMWARE_VERSION, version, SETTINGS_FIRMWARE_VERSION_SIZE);
}

void firmware_update_get_task(char* id)
{
    settings_read(SETTINGS_KEY_FIRMWARE_TASK, id, SETTINGS_FIRMWARE_TASK_SIZE);
}

void firmware_update_get_error(char* message, size_t size)
{
    // Without a saved reason, the new firmware crashed or the power was cut.
    if (!settings_read(SETTINGS_KEY_FIRMWARE_ERROR, message, size))
    {
        strlcpy(message, "The new firmware stopped before its check was done.", size);
    }
}

void firmware_update_set_loading(const char* version)
{
    firmware_update_clear();
    settings_save(SETTINGS_KEY_FIRMWARE_VERSION, version);
    s_state = FIRMWARE_UPDATE_LOADING;
}

bool firmware_update_set_ready(const char* id, const char* version)
{
    settings_remove(SETTINGS_KEY_FIRMWARE_ERROR);
    bool ok = settings_save(SETTINGS_KEY_FIRMWARE_TASK, id) &&
              settings_save(SETTINGS_KEY_FIRMWARE_VERSION, version) &&
              settings_save(SETTINGS_KEY_FIRMWARE_STATE, STATE_READY);

    s_state = ok ? FIRMWARE_UPDATE_READY : FIRMWARE_UPDATE_NONE;
    return ok;
}

const char* firmware_update_install(void)
{
    const esp_partition_t* slot = esp_ota_get_next_update_partition(NULL);

    if (!settings_save(SETTINGS_KEY_FIRMWARE_STATE, STATE_STARTED) ||
        esp_ota_set_boot_partition(slot) != ESP_OK)
    {
        firmware_update_clear();
        return "The stick can't start the new firmware.";
    }

    s_is_restarting = true;
    storage_restart_when_safe();
    return NULL;
}

bool firmware_update_confirm(void)
{
    if (s_state != FIRMWARE_UPDATE_CHECKING)
    {
        return true;
    }

    if (!storage_is_ok() || esp_ota_mark_app_valid_cancel_rollback() != ESP_OK)
    {
        return false;
    }

    ESP_LOGI(TAG, "the new firmware works");
    firmware_update_clear();
    return true;
}

void firmware_update_clear(void)
{
    settings_remove(SETTINGS_KEY_FIRMWARE_STATE);
    settings_remove(SETTINGS_KEY_FIRMWARE_TASK);
    settings_remove(SETTINGS_KEY_FIRMWARE_VERSION);
    settings_remove(SETTINGS_KEY_FIRMWARE_ERROR);
    s_state = FIRMWARE_UPDATE_NONE;
}
