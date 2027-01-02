#include "info_file.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <sdkconfig.h>

#include "info_file_text.h"
#include "storage.h"
#include "usb_drive.h"

#define PATH            STORAGE_FOLDER "/NETSTICK.TXT"
#define TASK_STACK_SIZE 5120
#define TASK_PRIORITY   1
#define CHECK_MS        5000
#define IDLE_MS         (CONFIG_NETSTICK_IDLE_SECONDS * 1000)

static const char* TAG = "info_file";

static char s_saved_text[INFO_FILE_TEXT_SIZE]; // what is on the drive, or empty
static char s_new_text[INFO_FILE_TEXT_SIZE];
static char s_last_text[INFO_FILE_TEXT_SIZE]; // from the last check
static bool s_is_from_user;

/**
 * @brief Read the file that is on the drive now.
 */
static void read_file(void)
{
    FILE* file = fopen(PATH, "rb");
    if (file == NULL)
    {
        return;
    }

    size_t length = fread(s_saved_text, 1, sizeof(s_saved_text) - 1, file);
    s_saved_text[length] = '\0';
    fclose(file);

    // The file is empty if the power was cut while the stick wrote it.
    s_is_from_user =
        length > 0 && strncmp(s_saved_text, INFO_FILE_TITLE, strlen(INFO_FILE_TITLE)) != 0;
    if (s_is_from_user)
    {
        ESP_LOGW(TAG, "%s is a file of the user, so the stick doesn't change it", PATH);
    }
}

/**
 * @brief Write s_new_text to the drive. The stick must have the drive.
 */
static void write_file(void)
{
    FILE* file = fopen(PATH, "wb");
    bool is_written = file != NULL && fputs(s_new_text, file) >= 0;
    bool is_closed = file != NULL && fclose(file) == 0;
    if (!is_written || !is_closed)
    {
        ESP_LOGW(TAG, "can't write %s", PATH);
    }

    // Also after a problem, like a full drive. Trying again would disconnect the machine each time.
    strlcpy(s_saved_text, s_new_text, sizeof(s_saved_text));
}

void info_file_prepare(void)
{
    if (!storage_is_ok())
    {
        return;
    }

    read_file();
    info_file_text_write(s_new_text);
    if (!s_is_from_user && strcmp(s_new_text, s_saved_text) != 0)
    {
        write_file();
    }
}

/**
 * @brief Write the file again if something changed, like the address.
 */
static void update_file(void)
{
    info_file_text_write(s_new_text);

    // Wait until the text stays the same, so that a few changes only need one update.
    bool is_stable = strcmp(s_new_text, s_last_text) == 0;
    strlcpy(s_last_text, s_new_text, sizeof(s_last_text));
    if (!is_stable || strcmp(s_new_text, s_saved_text) == 0)
    {
        return;
    }

    if (usb_drive_get_idle_ms() < IDLE_MS || storage_is_busy() || !storage_take())
    {
        return;
    }

    write_file();
    storage_give(true);
}

static void info_file_task(void* argument)
{
    for (;;)
    {
        vTaskDelay(pdMS_TO_TICKS(CHECK_MS));
        update_file();
    }
}

void info_file_start(void)
{
    if (storage_is_ok() && !s_is_from_user)
    {
        xTaskCreate(info_file_task, "info_file", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
    }
}
