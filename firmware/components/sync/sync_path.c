#include "sync_path.h"

#include <ctype.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>

// These numbers belong to the FNV-1a hash.
#define HASH_START  0xcbf29ce484222325
#define HASH_FACTOR 0x100000001b3

#define OWN_FILE_PREFIX "NETSTICK."

/**
 * @brief Check a file name or folder name.
 *
 * @param[in] name Start of the name
 * @param[in] length Length of the name
 */
static bool is_name_safe(const char* name, size_t length)
{
    // This also stops the names "." and "..", which are other folders.
    if (length == 0 || name[length - 1] == '.')
    {
        return false;
    }

    for (size_t i = 0; i < length; i++)
    {
        bool is_control_character = (uint8_t)name[i] < 0x20;
        if (is_control_character || strchr("\\:*?\"<>|", name[i]) != NULL)
        {
            return false;
        }
    }

    return true;
}

bool sync_path_is_safe(const char* path)
{
    bool is_own_file = strncasecmp(path, OWN_FILE_PREFIX, strlen(OWN_FILE_PREFIX)) == 0;
    if (strlen(path) >= SYNC_PATH_SIZE || is_own_file)
    {
        return false;
    }

    // Check the names between the slashes.
    const char* name = path;
    const char* slash = strchr(name, '/');
    while (slash != NULL)
    {
        if (!is_name_safe(name, (size_t)(slash - name)))
        {
            return false;
        }
        name = slash + 1;
        slash = strchr(name, '/');
    }

    return is_name_safe(name, strlen(name));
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
