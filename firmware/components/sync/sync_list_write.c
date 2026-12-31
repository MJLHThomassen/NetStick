// The functions of sync_list.h that change the list, or use its version.
#include "sync_list.h"

#include <stdarg.h>
#include <string.h>
#include <unistd.h>

#include <esp_log.h>

#include "storage_files.h"
#include "sync_manifest.h"

static const char* TAG = "sync_list_write";

static sync_list_version_t s_version;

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

bool sync_list_add_moving(const char* old_path, const char* new_path)
{
    return add_line(">%s|%s\n", old_path, new_path);
}

bool sync_list_add_version(void)
{
    bool is_up_to_date = s_version.etag[0] != '\0';
    return !is_up_to_date || add_line("=%s %s\n", s_version.etag, s_version.revision);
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
