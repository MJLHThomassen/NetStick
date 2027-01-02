#include "sync_manifest.h"

#include <stdlib.h>
#include <string.h>

#include <cJSON.h>

#include "server_client.h"
#include "sync_download.h"

#define PROTOCOL_VERSION     1
#define DEFAULT_POLL_SECONDS 30
#define MAX_MANIFEST_SIZE    (8 * 1024 * 1024)
#define MAX_CHANGED          4354819199.0 // the end of 2107, the last date that FAT can save

// ---- Read lines

/**
 * @brief Copy a text from JSON.
 *
 * @return false if there is no text, or if it is too long
 */
static bool copy_text(const cJSON* json, const char* key, char* text, size_t size)
{
    const cJSON* item = cJSON_GetObjectItem(json, key);

    if (!cJSON_IsString(item) || item->valuestring[0] == '\0')
    {
        return false;
    }

    return strlcpy(text, item->valuestring, size) < size;
}

static bool read_header(const cJSON* json, sync_manifest_header_t* header)
{
    const cJSON* version = cJSON_GetObjectItem(json, "netstick");
    const cJSON* file_count = cJSON_GetObjectItem(json, "files");
    const cJSON* poll_seconds = cJSON_GetObjectItem(json, "pollSeconds");

    if (!cJSON_IsNumber(version) || version->valueint != PROTOCOL_VERSION)
    {
        return false;
    }

    if (!cJSON_IsNumber(file_count) || file_count->valueint < 0)
    {
        return false;
    }

    header->file_count = file_count->valueint;
    header->poll_seconds =
        cJSON_IsNumber(poll_seconds) ? poll_seconds->valueint : DEFAULT_POLL_SECONDS;
    return copy_text(json, "revision", header->revision, sizeof(header->revision));
}

/**
 * @brief Read when a file changed.
 *
 * @return Seconds since 1970, or 0 if it is not known
 */
static int64_t read_changed(const cJSON* json)
{
    const cJSON* changed = cJSON_GetObjectItem(json, "changed");
    bool is_valid =
        cJSON_IsNumber(changed) && changed->valuedouble > 0 && changed->valuedouble <= MAX_CHANGED;
    return is_valid ? (int64_t)changed->valuedouble : 0;
}

static bool read_file(const cJSON* json, sync_file_t* file)
{
    const cJSON* size = cJSON_GetObjectItem(json, "size");
    if (!cJSON_IsNumber(size) || size->valuedouble < 0 || size->valuedouble >= UINT32_MAX)
    {
        return false;
    }
    file->size = (uint32_t)size->valuedouble;
    file->changed = read_changed(json);

    if (!copy_text(json, "path", file->path, sizeof(file->path)) ||
        !copy_text(json, "sha256", file->sha, sizeof(file->sha)))
    {
        return false;
    }

    bool is_sha = strspn(file->sha, "0123456789abcdef") == SYNC_FILE_SHA_LENGTH;
    return is_sha && sync_path_is_safe(file->path);
}

bool sync_manifest_parse_header(const char* line, sync_manifest_header_t* header)
{
    cJSON* json = cJSON_Parse(line);
    bool ok = read_header(json, header);
    cJSON_Delete(json);
    return ok;
}

bool sync_manifest_parse_file(const char* line, sync_file_t* file)
{
    cJSON* json = cJSON_Parse(line);
    bool ok = read_file(json, file);
    cJSON_Delete(json);
    return ok;
}

// ---- Download

/**
 * @brief Download the manifest to SYNC_PATH_MANIFEST.
 */
static bool save_manifest(sync_manifest_t* manifest, sync_error_t* error)
{
    sync_download_target_t target = {
        .file = sync_file_open(SYNC_PATH_MANIFEST, "wb"),
        .room = MAX_MANIFEST_SIZE,
    };
    if (target.file == NULL)
    {
        sync_error_set_write_failed(error);
        return false;
    }

    const server_client_request_t request = {
        .path = "/api/device/manifest",
        .expected_status = SERVER_CLIENT_OK,
        .receive = sync_download_receive,
        .argument = &target,
    };
    int status = server_client_send(&request);
    strlcpy(manifest->etag, server_client_get_etag(), sizeof(manifest->etag));

    if (!sync_file_close(target.file))
    {
        sync_error_set_write_failed(error);
        return false;
    }

    if (status != SERVER_CLIENT_OK)
    {
        sync_error_set(error, "%s", server_client_get_error());
        return false;
    }

    return true;
}

static int compare_hashes(const void* a, const void* b)
{
    uint64_t first = *(const uint64_t*)a;
    uint64_t second = *(const uint64_t*)b;

    if (first < second)
    {
        return -1;
    }

    return first > second ? 1 : 0;
}

/**
 * @brief Read the paths of all files.
 *
 * @return true if the number of files is right
 */
static bool read_path_hashes(FILE* file, sync_manifest_t* manifest)
{
    const int expected_count = manifest->header.file_count;
    char line[SYNC_FILE_LINE_SIZE];
    sync_file_t entry;
    int count = 0;

    while (count < expected_count && sync_file_read_line(file, line) &&
           sync_manifest_parse_file(line, &entry))
    {
        manifest->path_hashes[count] = sync_path_hash(entry.path);
        count++;
    }

    return count == expected_count;
}

/**
 * @brief Read the saved manifest, and check if it is complete.
 */
static bool read_manifest(FILE* file, sync_manifest_t* manifest, sync_error_t* error)
{
    sync_error_set(error, "The file list from the server is not complete.");

    char line[SYNC_FILE_LINE_SIZE];
    if (!sync_file_read_line(file, line) || !sync_manifest_parse_header(line, &manifest->header))
    {
        return false;
    }

    // One extra, because malloc(0) can return NULL.
    size_t count = (size_t)manifest->header.file_count;
    manifest->path_hashes = malloc((count + 1) * sizeof(uint64_t));
    if (manifest->path_hashes == NULL)
    {
        sync_error_set(error, "There are too many files for this stick.");
        return false;
    }

    if (!read_path_hashes(file, manifest))
    {
        sync_manifest_free(manifest);
        return false;
    }

    // Finding a hash is much faster in a sorted list.
    qsort(manifest->path_hashes, count, sizeof(uint64_t), compare_hashes);
    return true;
}

bool sync_manifest_download(sync_manifest_t* manifest, sync_error_t* error)
{
    memset(manifest, 0, sizeof(*manifest));

    if (!save_manifest(manifest, error))
    {
        return false;
    }

    FILE* file = sync_file_open(SYNC_PATH_MANIFEST, "rb");
    if (file == NULL)
    {
        sync_error_set(error, "The stick can't read its drive.");
        return false;
    }

    bool ok = read_manifest(file, manifest, error);
    fclose(file);
    return ok;
}

bool sync_manifest_has_file(const sync_manifest_t* manifest, uint64_t path_hash)
{
    size_t count = (size_t)manifest->header.file_count;
    const uint64_t* found =
        bsearch(&path_hash, manifest->path_hashes, count, sizeof(uint64_t), compare_hashes);
    return found != NULL;
}

void sync_manifest_free(sync_manifest_t* manifest)
{
    free(manifest->path_hashes);
    manifest->path_hashes = NULL;
}
