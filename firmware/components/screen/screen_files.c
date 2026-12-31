#include "screen_files.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "storage.h"
#include "storage_files.h"
#include "storage_list.h"
#include "usb_drive.h"

#define TASK_STACK_SIZE 5120
#define TASK_PRIORITY   1
#define CHECK_MS        2000

// FAT saves a date in 16 bits: 7 bits for the years since 1980, 4 for the month, 5 for the day.
#define FAT_FIRST_YEAR 1980

static const char* const MONTHS[] = {
    "Jan",
    "Feb",
    "Mar",
    "Apr",
    "May",
    "Jun",
    "Jul",
    "Aug",
    "Sep",
    "Oct",
    "Nov",
    "Dec",
};

/**
 * @brief The files that were found so far.
 */
typedef struct search_s
{
    screen_files_t files;
    uint32_t newest_change;
} search_t;

static screen_files_t s_files;
static search_t s_search; // not on the stack, because it is large

// Makes sure that nobody reads the result while it changes.
static SemaphoreHandle_t s_lock;

/**
 * @brief Write a FAT date as text.
 *
 * A file gets the year 1980 if the stick didn't know the time yet. Then the text is empty.
 */
static void write_date(uint32_t changed, char date[SCREEN_FILES_DATE_SIZE])
{
    uint32_t fat_date = changed >> 16;
    int year = FAT_FIRST_YEAR + (int)(fat_date >> 9);
    int month = (int)(fat_date >> 5) & 0x0F;
    int day = (int)fat_date & 0x1F;

    date[0] = '\0';
    if (year > FAT_FIRST_YEAR && month >= 1 && month <= 12 && day >= 1)
    {
        snprintf(date, SCREEN_FILES_DATE_SIZE, "%d %s %d", day, MONTHS[month - 1], year);
    }
}

/**
 * @brief Remember a file as the newest one.
 */
static void set_newest(search_t* search, const storage_list_entry_t* entry)
{
    screen_files_t* files = &search->files;
    const char* slash = strrchr(entry->path, '/');
    const char* name = slash != NULL ? slash + 1 : entry->path;
    const char* folder = entry->path;
    size_t folder_length = slash != NULL ? (size_t)(slash - entry->path) : 0;

    // Only show the last folder of a path like "Flowers/Spring/Tulip.pes".
    for (size_t i = 0; i < folder_length; i++)
    {
        if (entry->path[i] == '/')
        {
            folder = &entry->path[i + 1];
        }
    }
    folder_length -= (size_t)(folder - entry->path);

    strlcpy(files->name, name, sizeof(files->name));
    snprintf(files->folder, sizeof(files->folder), "%.*s", (int)folder_length, folder);
    write_date(entry->changed, files->date);
    search->newest_change = entry->changed;
}

static bool check_file(void* argument, const storage_list_entry_t* entry)
{
    search_t* search = argument;
    if (entry->is_folder)
    {
        return true;
    }

    search->files.count++;
    if (entry->changed >= search->newest_change)
    {
        set_newest(search, entry);
    }

    return true;
}

/**
 * @brief Look at all files. The machine can keep reading the drive.
 *
 * @return false if this doesn't work now
 */
static bool look_at_drive(void)
{
    if (!storage_borrow())
    {
        return false;
    }

    s_search = (search_t){0};
    bool ok = storage_list_run("", check_file, &s_search);

    uint64_t total_bytes;
    uint64_t free_bytes;
    storage_files_get_space(&total_bytes, &free_bytes); // also for storage_files_get_known_space()
    storage_return();

    if (ok)
    {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        s_files = s_search.files;
        xSemaphoreGive(s_lock);
    }

    return ok;
}

static void screen_files_task(void* argument)
{
    bool is_known = false;
    uint32_t known_changes = 0; // by the stick
    uint32_t known_writes = 0;  // by the machine

    for (;;)
    {
        uint32_t changes = storage_get_change_count();
        uint32_t writes = usb_drive_get_write_count();
        bool is_same = is_known && changes == known_changes && writes == known_writes;

        if (!is_same && look_at_drive())
        {
            is_known = true;
            known_changes = changes;
            known_writes = writes;
        }

        vTaskDelay(pdMS_TO_TICKS(CHECK_MS));
    }
}

void screen_files_start(void)
{
    s_lock = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_lock != NULL ? ESP_OK : ESP_ERR_NO_MEM);
    xTaskCreate(screen_files_task, "screen_files", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
}

void screen_files_get(screen_files_t* files)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    *files = s_files;
    xSemaphoreGive(s_lock);
}
