#include "storage_path.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define OWN_FILE_PREFIX "NETSTICK."
#define MAX_NUMBER      99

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

bool storage_path_is_safe(const char* path)
{
    bool is_own_file = strncasecmp(path, OWN_FILE_PREFIX, strlen(OWN_FILE_PREFIX)) == 0;
    if (is_own_file)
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

/**
 * @brief Get the length of a path without the end of the name, like ".pes".
 */
static size_t get_length_without_extension(const char* path)
{
    const char* slash = strrchr(path, '/');
    const char* dot = strrchr(path, '.');

    // A dot in a folder name, or at the start of the name, is not the start of an extension.
    bool has_extension = dot != NULL && (slash == NULL || dot > slash + 1);
    return has_extension ? (size_t)(dot - path) : strlen(path);
}

bool storage_path_find_free(const char* full_path, char* free_path, size_t size)
{
    const int length = (int)get_length_without_extension(full_path);
    const char* extension = &full_path[length];

    for (int number = 2; number <= MAX_NUMBER; number++)
    {
        int new_length =
            snprintf(free_path, size, "%.*s %d%s", length, full_path, number, extension);
        if ((size_t)new_length >= size)
        {
            return false;
        }

        struct stat info;
        if (stat(free_path, &info) != 0)
        {
            return true;
        }
    }

    return false;
}
