#include "sync_new_firmware.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "firmware_update.h"
#include "server_client.h"
#include "sync_firmware_download.h"
#include "sync_new_firmware_task.h"
#include "sync_release.h"

#define US_PER_SECOND 1000000LL
#define CHECK_EVERY_S (24 * 60 * 60)
#define TRY_AGAIN_S   (10 * 60) // if GitHub didn't answer
#define MIN_PAUSE_S   120       // if the user opens the web page many times

static const char* TAG = "sync_new_firmware";

// The web page, the screen and the sync task use these. Only use them between lock() and unlock().
static SemaphoreHandle_t s_lock;
static sync_new_firmware_t s_firmware;
static sync_release_t s_release;
static bool s_is_check_needed = true;
static bool s_is_install_needed;
static int64_t s_checked_at_us;
static int s_next_check_s;

static bool was_checked_in_last(int seconds)
{
    return s_checked_at_us > 0 && esp_timer_get_time() - s_checked_at_us < seconds * US_PER_SECOND;
}

// ---- Functions for the sync task

/**
 * @brief Remember the newest release.
 */
static void save_release(const sync_release_t* release)
{
    const char* version = release->image.version;

    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (strcmp(version, s_firmware.version) != 0)
    {
        s_firmware.error[0] = '\0'; // it was about another version
    }
    strlcpy(s_firmware.version, version, sizeof(s_firmware.version));
    free(s_release.news);
    s_release = *release;
    xSemaphoreGive(s_lock);

    if (version[0] != '\0')
    {
        ESP_LOGI(TAG, "new firmware is ready to install: %s", version);
    }
    else
    {
        ESP_LOGI(TAG, "looked for new firmware, this is the newest");
    }
}

static void check(void)
{
    server_client_close(); // the secure connection to GitHub needs a lot of memory

    sync_release_t release;
    bool ok = sync_release_get(&release);
    if (ok)
    {
        save_release(&release);
        firmware_update_confirm(); // this firmware can get other firmware, so it can be fixed
    }

    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_is_check_needed = false;
    s_checked_at_us = esp_timer_get_time();
    s_next_check_s = ok ? CHECK_EVERY_S : TRY_AGAIN_S;
    xSemaphoreGive(s_lock);
}

static void install(const firmware_update_image_t* image)
{
    const char* problem = sync_firmware_download(image, "");

    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_firmware.is_starting = false;
    strlcpy(s_firmware.error, problem != NULL ? problem : "", sizeof(s_firmware.error));
    xSemaphoreGive(s_lock);
}

void sync_new_firmware_prepare(void)
{
    s_lock = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_lock != NULL ? ESP_OK : ESP_ERR_NO_MEM);
}

void sync_new_firmware_run(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool is_install_needed = s_is_install_needed;
    bool is_check_needed = s_is_check_needed || !was_checked_in_last(s_next_check_s);
    firmware_update_image_t image = s_release.image;
    s_is_install_needed = false;
    xSemaphoreGive(s_lock);

    if (is_install_needed)
    {
        install(&image);
    }
    else if (is_check_needed)
    {
        check();
    }
}

void sync_new_firmware_set_error(const char* message)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    strlcpy(s_firmware.error, message, sizeof(s_firmware.error));
    xSemaphoreGive(s_lock);
}

// ---- Functions for other components

void sync_new_firmware_get(sync_new_firmware_t* firmware)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    *firmware = s_firmware;
    xSemaphoreGive(s_lock);
}

char* sync_new_firmware_copy_news(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    char* copy = s_release.news != NULL ? strdup(s_release.news) : NULL;
    xSemaphoreGive(s_lock);
    return copy;
}

void sync_new_firmware_check(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool is_needed = !was_checked_in_last(MIN_PAUSE_S);
    s_is_check_needed = s_is_check_needed || is_needed;
    xSemaphoreGive(s_lock);

    if (is_needed)
    {
        sync_wake();
    }
}

bool sync_new_firmware_install(const char* version)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool ok = version[0] != '\0' && strcmp(version, s_firmware.version) == 0;
    if (ok)
    {
        s_is_install_needed = true;
        s_firmware.is_starting = true;
        s_firmware.error[0] = '\0';
    }
    xSemaphoreGive(s_lock);

    if (ok)
    {
        sync_wake();
    }
    return ok;
}
