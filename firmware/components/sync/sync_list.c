#include "sync_list.h"

#include <stdlib.h>
#include <string.h>

#define ROOM_STEP 128 // how many items to add when the memory is full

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
