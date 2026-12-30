#include "sync_path.h"

#include <ctype.h>
#include <stddef.h>
#include <string.h>

#include "storage_path.h"

// These numbers belong to the FNV-1a hash.
#define HASH_START  0xcbf29ce484222325
#define HASH_FACTOR 0x100000001b3

bool sync_path_is_safe(const char* path)
{
    return strlen(path) < SYNC_PATH_SIZE && storage_path_is_safe(path);
}

void sync_path_get_full(const char* path, char* full_path)
{
    strlcpy(full_path, STORAGE_FOLDER "/", SYNC_PATH_FULL_SIZE);
    strlcat(full_path, path, SYNC_PATH_FULL_SIZE);
}

const char* sync_path_from_full(const char* full_path)
{
    return full_path + strlen(STORAGE_FOLDER "/");
}

uint64_t sync_path_hash(const char* text)
{
    uint64_t hash = HASH_START;

    for (size_t i = 0; text[i] != '\0'; i++)
    {
        hash = (hash ^ (uint8_t)text[i]) * HASH_FACTOR;
    }

    return hash;
}

uint64_t sync_path_hash_any_case(const char* text)
{
    uint64_t hash = HASH_START;

    for (size_t i = 0; text[i] != '\0'; i++)
    {
        hash = (hash ^ (uint8_t)tolower((uint8_t)text[i])) * HASH_FACTOR;
    }

    return hash;
}
