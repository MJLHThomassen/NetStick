#include "sync_list.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <esp_log.h>

#include "storage_files.h"
#include "sync_manifest.h"

#define ROOM_STEP 128 // how many items to add when the memory is full

static const char* TAG = "sync_list";

static sync_list_version_t s_version;

// ---- Read

static sync_list_item_t* find_item(const sync_list_t* list, uint64_t path_hash)
{
    for (size_t i = 0; i < list->count; i++)
    {
        if (list->items[i].path_hash == path_hash)
        {
            return &list->items[i];
        }
    }

    return NULL;
}

/**
 * @brief Make room for one more item.
 */
static bool make_room(sync_list_t* list)
{
    if (list->count < list->room)
    {
        return true;
    }

    size_t room = list->room + ROOM_STEP;
    sync_list_item_t* items = realloc(list->items, room * sizeof(*items));
    if (items == NULL)
    {
        return false;
    }

    list->items = items;
    list->room = room;
    return true;
}

/**
 * @brief Add an item. If the path is in the list already, the new item replaces the old one.
 */
static bool put_item(sync_list_t* list, const sync_list_item_t* item)
{
    sync_list_item_t* old_item = find_item(list, item->path_hash);
    if (old_item != NULL)
    {
        *old_item = *item;
        return true;
    }

    if (!make_room(list))
    {
        return false;
    }

    list->items[list->count] = *item;
    list->count++;
    return true;
}

static void remove_item(sync_list_t* list, uint64_t path_hash)
{
    sync_list_item_t* item = find_item(list, path_hash);

    if (item != NULL)
    {
        // The order doesn't matter, so move the last item to the empty place.
        list->count--;
        *item = list->items[list->count];
    }
}

/**
 * @brief Split a line like "+<sha> <path>".
 *
 * @param[in,out] line The line. It is cut after the SHA-256.
 * @param[out] sha Gets the start of the SHA-256
 * @param[out] path Gets the start of the path
 *
 * @return false if the line is too short
 */
static bool split_line(char* line, const char** sha, const char** path)
{
    const size_t path_start = 1 + SYNC_FILE_SHA_LENGTH + 1;
    if (strlen(line) <= path_start)
    {
        return false;
    }

    line[path_start - 1] = '\0';
    *sha = &line[1];
    *path = &line[path_start];
    return true;
}

/**
 * @brief Change the list in memory the way a line says.
 *
 * @return false if there is not enough memory
 */
static bool apply_line(sync_list_t* list, char* line, long position, sync_list_hash_t hash_path)
{
    if (line[0] == '-')
    {
        remove_item(list, hash_path(&line[1]));
        return true;
    }

    const char* sha;
    const char* path;
    if (line[0] != '+' || !split_line(line, &sha, &path))
    {
        return true; // the other lines are not important here
    }

    const sync_list_item_t item = {
        .path_hash = hash_path(path),
        .sha_hash = sync_path_hash(sha),
        .position = position,
    };
    return put_item(list, &item);
}

bool sync_list_read(sync_list_t* list, sync_list_hash_t hash_path)
{
    memset(list, 0, sizeof(*list));

    FILE* file = sync_file_open(SYNC_PATH_LIST, "rb");
    if (file == NULL)
    {
        return true; // nothing was synced yet
    }

    char line[SYNC_FILE_LINE_SIZE];
    long position = 0;
    bool ok = true;

    while (ok && sync_file_read_line(file, line))
    {
        ok = apply_line(list, line, position, hash_path);
        position = ftell(file);
    }

    fclose(file);
    return ok;
}

void sync_list_free(sync_list_t* list)
{
    free(list->items);
    memset(list, 0, sizeof(*list));
}

const sync_list_item_t* sync_list_find(const sync_list_t* list, uint64_t path_hash)
{
    return find_item(list, path_hash);
}

bool sync_list_read_path(const sync_list_item_t* item, char* path)
{
    FILE* file = fopen(SYNC_PATH_LIST, "rb");
    if (file == NULL)
    {
        return false;
    }

    char line[SYNC_FILE_LINE_SIZE];
    bool ok = fseek(file, item->position, SEEK_SET) == 0 && sync_file_read_line(file, line);
    fclose(file);

    const char* sha;
    const char* path_in_line;
    if (!ok || !split_line(line, &sha, &path_in_line) || !sync_path_is_safe(path_in_line))
    {
        return false;
    }

    strlcpy(path, path_in_line, SYNC_PATH_SIZE);
    return true;
}

// ---- Write

/**
 * @brief Add a line to the end of the list.
 */
static bool add_line(const char* format, ...)
{
    FILE* file = sync_file_open(SYNC_PATH_LIST, "ab");
    if (file == NULL)
    {
        return false;
    }

    va_list arguments;
    va_start(arguments, format);
    vfprintf(file, format, arguments);
    va_end(arguments);

    return sync_file_close(file);
}

bool sync_list_add_synced(const char* sha, const char* path)
{
    return add_line("+%s %s\n", sha, path);
}

bool sync_list_add_removed(const char* path)
{
    return add_line("-%s\n", path);
}

bool sync_list_add_renaming(const char* sha, const char* path)
{
    return add_line("*%s %s\n", sha, path);
}

bool sync_list_add_removing(const char* short_path)
{
    return add_line("~%s\n", short_path);
}

/**
 * @brief Write all files from the manifest to a new list.
 */
static bool write_new_list(FILE* manifest, FILE* new_list, const sync_list_version_t* version)
{
    char line[SYNC_FILE_LINE_SIZE];
    if (!sync_file_read_line(manifest, line)) // the first line has no file
    {
        return false;
    }

    while (sync_file_read_line(manifest, line))
    {
        sync_file_t file;
        if (!sync_manifest_parse_file(line, &file) ||
            fprintf(new_list, "+%s %s\n", file.sha, file.path) < 0)
        {
            return false;
        }
    }

    return fprintf(new_list, "=%s %s\n", version->etag, version->revision) > 0;
}

/**
 * @brief Make the new list from the manifest.
 */
static bool make_new_list(const sync_list_version_t* version)
{
    FILE* manifest = sync_file_open(SYNC_PATH_MANIFEST, "rb");
    if (manifest == NULL)
    {
        return false;
    }

    FILE* new_list = sync_file_open(SYNC_PATH_NEW_LIST, "wb");
    if (new_list == NULL)
    {
        fclose(manifest);
        return false;
    }

    bool is_written = write_new_list(manifest, new_list, version);
    bool is_closed = sync_file_close(new_list);
    fclose(manifest);
    return is_written && is_closed;
}

bool sync_list_replace(const sync_list_version_t* version)
{
    if (!make_new_list(version))
    {
        return false;
    }

    // If the power is cut between these two lines, sync_recovery.c uses the new list.
    unlink(SYNC_PATH_LIST);
    if (rename(SYNC_PATH_NEW_LIST, SYNC_PATH_LIST) != 0)
    {
        return false;
    }

    storage_files_hide(SYNC_PATH_LIST);
    s_version = *version;
    return true;
}

// ---- The version

/**
 * @brief Read a line like "=<etag> <revision>".
 */
static bool parse_version(const char* line, sync_list_version_t* version)
{
    // The numbers are the sizes of the texts, without the '\0' at the end.
    return line[0] == '=' && sscanf(line, "=%95s %64s", version->etag, version->revision) == 2;
}

bool sync_list_read_end(const char* full_path, char* line)
{
    line[0] = '\0';
    sync_list_clear_version();

    FILE* file = sync_file_open(full_path, "rb");
    if (file == NULL)
    {
        return false;
    }

    // Read all lines. The last one that is complete stays in "line".
    char next_line[SYNC_FILE_LINE_SIZE];
    long end = 0;
    while (sync_file_read_line(file, next_line))
    {
        strlcpy(line, next_line, SYNC_FILE_LINE_SIZE);
        end = ftell(file);
    }

    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fclose(file);

    if (end != size)
    {
        ESP_LOGW(TAG, "the last line of the list is not complete");
        truncate(full_path, end);
        return false;
    }

    if (!parse_version(line, &s_version))
    {
        sync_list_clear_version();
        return false;
    }

    return true;
}

const sync_list_version_t* sync_list_get_version(void)
{
    return &s_version;
}

void sync_list_clear_version(void)
{
    s_version.etag[0] = '\0';
    s_version.revision[0] = '\0';
}
