#include "storage_list.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <ff.h>

#include "storage_fat.h"

#define MAX_PATH_SIZE 512
#define MAX_DEPTH     16 // folders inside folders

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
 * @brief Pass a file to the callback, or list the files in a folder.
 */
static bool list_entry(list_state_t* state, int depth)
{
    bool is_folder = (state->entry.fattrib & AM_DIR) != 0;

    if (is_folder)
    {
        return depth >= MAX_DEPTH || list_folder(state, depth + 1);
    }

    // Skip the "0:/" at the start.
    const char* path = state->path + strlen(storage_fat_get_prefix()) + 1;
    return state->callback(state->argument, path, (uint32_t)state->entry.fsize);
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

bool storage_list_files(storage_list_callback_t callback, void* argument)
{
    list_state_t* state = malloc(sizeof(*state));
    if (state == NULL)
    {
        return false;
    }

    strlcpy(state->path, storage_fat_get_prefix(), sizeof(state->path));
    state->callback = callback;
    state->argument = argument;
    bool ok = list_folder(state, 0);

    free(state);
    return ok;
}
