#include "storage_list.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include <ff.h>

#include "storage_fat.h"

#define MAX_PATH_SIZE  512
#define MAX_DEPTH      16   // folders inside folders
#define FAT_FIRST_YEAR 1980 // FAT counts the years from here

/**
 * @brief Everything that is needed while the folders are read.
 */
typedef struct list_state_s
{
    char path[MAX_PATH_SIZE]; // the current folder or file, for FatFs
    FILINFO entry;            // the file or folder that was read last
    storage_list_callback_t callback;
    void* argument;
} list_state_t;

/**
 * @brief Check if the user doesn't need to see a file or folder.
 */
static bool is_hidden(const FILINFO* entry, int depth)
{
    if ((entry->fattrib & (AM_HID | AM_SYS)) != 0 || entry->fname[0] == '.')
    {
        return true;
    }

    if (strcasecmp(entry->fname, "System Volume Information") == 0)
    {
        return true;
    }

    // The stick's own files are in the top folder.
    return depth == 0 && strncasecmp(entry->fname, "NETSTICK.", strlen("NETSTICK.")) == 0;
}

static bool list_folder(list_state_t* state, int depth);

/**
 * @brief Pass a file or folder to the callback, and list the files in the folder.
 */
static bool list_entry(list_state_t* state, int depth)
{
    const FILINFO* info = &state->entry;
    const storage_list_entry_t entry = {
        .path = state->path + strlen(storage_fat_get_prefix()) + 1, // skip the "0:/" at the start
        .is_folder = (info->fattrib & AM_DIR) != 0,
        .size = (uint32_t)info->fsize,
        .changed = ((uint32_t)info->fdate << 16) | info->ftime,
    };

    if (!state->callback(state->argument, &entry))
    {
        return false;
    }

    return !entry.is_folder || depth >= MAX_DEPTH || list_folder(state, depth + 1);
}

/**
 * @brief List the files in state->path, and in all folders in it.
 *
 * This function calls itself for every folder that it finds.
 */
static bool list_folder(list_state_t* state, int depth)
{
    FF_DIR folder;
    if (f_opendir(&folder, state->path) != FR_OK)
    {
        return false;
    }

    const size_t folder_length = strlen(state->path);
    const size_t room = sizeof(state->path) - folder_length;
    bool ok = true;

    while (ok)
    {
        ok = f_readdir(&folder, &state->entry) == FR_OK;

        bool is_end = state->entry.fname[0] == '\0';
        if (!ok || is_end)
        {
            break;
        }

        if (is_hidden(&state->entry, depth))
        {
            continue;
        }

        // Add the name to the path, and remove it again afterwards.
        int length = snprintf(state->path + folder_length, room, "/%s", state->entry.fname);
        if ((size_t)length < room)
        {
            ok = list_entry(state, depth);
        }
        state->path[folder_length] = '\0';
    }

    f_closedir(&folder);
    return ok;
}

bool storage_list_run(const char* folder, storage_list_callback_t callback, void* argument)
{
    list_state_t* state = malloc(sizeof(*state));
    if (state == NULL)
    {
        return false;
    }

    // The stick's own files are only hidden in the top folder.
    bool is_top = folder[0] == '\0';
    const char* slash = is_top ? "" : "/";
    snprintf(state->path, sizeof(state->path), "%s%s%s", storage_fat_get_prefix(), slash, folder);

    state->callback = callback;
    state->argument = argument;
    bool ok = list_folder(state, is_top ? 0 : 1);

    free(state);
    return ok;
}

int64_t storage_list_get_time(uint32_t changed)
{
    // FAT puts the date in the high 16 bits, and the time in the low ones.
    struct tm parts = {
        .tm_year = (int)(changed >> 25) + FAT_FIRST_YEAR - 1900, // tm_year counts from 1900
        .tm_mon = (int)((changed >> 21) & 0x0F) - 1,             // tm_mon starts at 0
        .tm_mday = (int)((changed >> 16) & 0x1F),
        .tm_hour = (int)((changed >> 11) & 0x1F),
        .tm_min = (int)((changed >> 5) & 0x3F),
        .tm_sec = (int)(changed & 0x1F) * 2, // FAT counts in steps of 2 seconds
    };

    bool has_month = parts.tm_mon >= 0 && parts.tm_mon < 12;
    if (parts.tm_year <= FAT_FIRST_YEAR - 1900 || !has_month || parts.tm_mday == 0)
    {
        return 0;
    }

    // The stick has no time zone, so mktime() uses GMT.
    return (int64_t)mktime(&parts);
}
