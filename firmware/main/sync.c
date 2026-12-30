// Keeps the files on the drive the same as on the server. See docs/sync-protocol.md.
//
// The stick has to know which files it put on the drive, because all other files belong to the user.
// It keeps a list in a hidden file on the drive, so the list always matches the drive or SD card.
// Every line is a change:
//   +<sha256> <path>       this file was synced
//   -<path>                this file was removed
//   *<sha256> <path>       this file is about to get its real name
//   ~<short path>          this file or folder is about to be removed
//   =<etag> <revision>     everything above is up to date with the server
// The ETag only counts if it is on the last line. A line that is not complete is ignored.
#include "sync.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "cJSON.h"
#include "client.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "net.h"
#include "psa/crypto.h"
#include "sdkconfig.h"
#include "settings.h"
#include "storage.h"

static const char *TAG = "sync";

#define LIST_NAME    "NETSTICK.DAT"
#define LIST         STORAGE_MOUNT "/" LIST_NAME
#define LIST_NEW     STORAGE_MOUNT "/NETSTICK.NEW" // the next LIST
#define MANIFEST     STORAGE_MOUNT "/NETSTICK.LST" // file list from the server
#define PART         STORAGE_MOUNT "/NETSTICK.TMP" // file that is being downloaded

#define PATH_BYTES   95
#define SHA_CHARS    64
#define LINE_SIZE    512
#define BUFFER_SIZE  4096
#define FULL_SIZE    (sizeof STORAGE_MOUNT + 1 + PATH_BYTES)
#define RETRY_MIN_S  30
#define RETRY_MAX_S  600
#define RETRY_FILE_S (6 * 3600) // for a file that doesn't fit or has the name of another file

typedef struct {
    char path[PATH_BYTES + 1];
    char sha[SHA_CHARS + 1];
    uint32_t size;
} file_t;

/** A file from the list on the drive. Hashes save memory, because there can be thousands. */
typedef struct {
    uint64_t path;
    uint64_t sha;
    long line; // where to find the path in LIST
} synced_t;

static TaskHandle_t s_task;
static SemaphoreHandle_t s_lock;
static sync_state_t s_state = SYNC_CONNECTING;
static char s_message[200];

static char s_etag[96];
static char s_revision[65];
static uint64_t s_total, s_free;
static bool s_report_due;     // tell the server the state of the drive
static int s_poll_seconds = 30;

static char s_failed_revision[65];
static int64_t s_retry_at;
static int s_retry_seconds;
static bool s_own_due = true; // the user's own files may have changed
static uint64_t s_own_hash;   // of the last list that the server has
static uint32_t s_own_writes; // storage_writes() when the list was made
static int64_t s_own_retry_at;

static bool s_file_problem; // the last update only failed because of some files

// ---- State

static void set_state(sync_state_t state, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_state = state;
    vsnprintf(s_message, sizeof s_message, format, args);
    ESP_LOGI(TAG, "%s", s_message);
    xSemaphoreGive(s_lock);
    va_end(args);
}

sync_state_t sync_state(void)
{
    return s_state;
}

sync_state_t sync_message(char *message, size_t size)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    sync_state_t state = s_state;
    strlcpy(message, s_message, size);
    xSemaphoreGive(s_lock);
    return state;
}

// ---- Helpers

static uint64_t hash_text(const char *text)
{
    uint64_t hash = 0xcbf29ce484222325;
    for (; *text; text++) {
        hash = (hash ^ (uint8_t)*text) * 0x100000001b3;
    }
    return hash;
}

/** Hash a path. FAT sees upper and lower case as the same name, so this does too. */
static uint64_t hash_any_case(const char *path)
{
    uint64_t hash = 0xcbf29ce484222325;
    for (; *path; path++) {
        hash = (hash ^ (uint8_t)tolower((uint8_t)*path)) * 0x100000001b3;
    }
    return hash;
}

static void full_path(char *full, const char *path)
{
    strlcpy(full, STORAGE_MOUNT "/", FULL_SIZE);
    strlcat(full, path, FULL_SIZE);
}

/**
 * Read a line without the line break.
 * @return false at the end of the file, or if the line is not complete
 */
static bool read_line(FILE *file, char *line)
{
    if (!fgets(line, LINE_SIZE, file)) {
        return false;
    }
    size_t length = strlen(line);
    if (length == 0 || line[length - 1] != '\n') {
        return false;
    }
    line[length - 1] = '\0';
    return true;
}

static FILE *open_file(const char *path, const char *mode)
{
    FILE *file = fopen(path, mode);
    if (file) {
        setvbuf(file, NULL, _IOFBF, BUFFER_SIZE);
    } else if (errno != ENOENT) {
        ESP_LOGE(TAG, "can't open %s: %s", path, strerror(errno));
    }
    return file;
}

/**
 * Write everything to the drive and close the file.
 * @return true if all writes worked
 */
static bool close_file(FILE *file)
{
    bool ok = !ferror(file) && fflush(file) == 0 && fsync(fileno(file)) == 0;
    ok = fclose(file) == 0 && ok;
    if (!ok) {
        ESP_LOGE(TAG, "can't write to the drive: %s", strerror(errno));
    }
    return ok;
}

/** @return true if the file exists and has this content */
static bool file_matches(const char *full, const file_t *want)
{
    struct stat info;
    if (stat(full, &info) != 0 || !S_ISREG(info.st_mode) || (uint32_t)info.st_size != want->size) {
        return false;
    }
    FILE *file = fopen(full, "rb");
    uint8_t *buffer = malloc(BUFFER_SIZE);
    if (!file || !buffer) {
        if (file) {
            fclose(file);
        }
        free(buffer);
        return false;
    }
    setvbuf(file, NULL, _IONBF, 0);
    psa_hash_operation_t sha = PSA_HASH_OPERATION_INIT;
    bool ok = psa_crypto_init() == PSA_SUCCESS && psa_hash_setup(&sha, PSA_ALG_SHA_256) == PSA_SUCCESS;
    size_t size;
    while (ok && (size = fread(buffer, 1, BUFFER_SIZE, file)) > 0) {
        ok = psa_hash_update(&sha, buffer, size) == PSA_SUCCESS;
    }
    uint8_t digest[32] = {0};
    ok = ok && !ferror(file) && psa_hash_finish(&sha, digest, sizeof digest, &size) == PSA_SUCCESS;
    psa_hash_abort(&sha);
    fclose(file);
    free(buffer);

    char hex[SHA_CHARS + 1];
    for (int i = 0; i < 32; i++) {
        snprintf(hex + i * 2, 3, "%02x", digest[i]);
    }
    return ok && strcmp(hex, want->sha) == 0;
}

// ---- The list of synced files

/**
 * Read the ETag if the last line of a list has one. Removes a last line that is not complete.
 * @param last Gets the last line. Must have room for LINE_SIZE bytes.
 * @return true if there is an ETag
 */
static bool read_list_end(const char *path, char *last)
{
    last[0] = '\0';
    s_etag[0] = '\0';
    s_revision[0] = '\0';
    FILE *file = open_file(path, "rb");
    if (!file) {
        return false;
    }
    char line[LINE_SIZE];
    long end = 0;
    bool current = false;
    while (read_line(file, line)) {
        end = ftell(file);
        strlcpy(last, line, LINE_SIZE);
        current = line[0] == '=' && sscanf(line, "=%95s %64s", s_etag, s_revision) == 2;
    }
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fclose(file);
    if (end != size) {
        current = false;
        ESP_LOGW(TAG, "the last line of the list is not complete");
        truncate(path, end);
    }
    if (!current) {
        s_etag[0] = '\0';
        s_revision[0] = '\0';
    }
    return current;
}

static bool add_line(const char *format, ...)
{
    FILE *file = fopen(LIST, "ab");
    if (!file) {
        ESP_LOGE(TAG, "can't open the list: %s", strerror(errno));
        return false;
    }
    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    return close_file(file);
}

/**
 * Read the list of synced files.
 * @param hash_path Makes the hashes of the paths
 * @return false if there is not enough memory
 */
static bool read_list(synced_t **files, size_t *count, uint64_t (*hash_path)(const char *))
{
    *files = NULL;
    *count = 0;
    size_t room = 0;
    FILE *file = open_file(LIST, "rb");
    if (!file) {
        return true;
    }
    char line[LINE_SIZE];
    bool ok = true;
    for (long start = 0; ok && read_line(file, line); start = ftell(file)) {
        bool added = line[0] == '+' && strlen(line) > SHA_CHARS + 2;
        if (!added && line[0] != '-') {
            continue;
        }
        uint64_t path = hash_path(added ? line + SHA_CHARS + 2 : line + 1);
        size_t i = 0;
        while (i < *count && (*files)[i].path != path) {
            i++;
        }
        if (!added) {
            if (i < *count) {
                (*files)[i] = (*files)[--*count];
            }
            continue;
        }
        if (i == room) {
            room += 128;
            synced_t *more = realloc(*files, room * sizeof **files);
            if (!more) {
                ok = false;
                break;
            }
            *files = more;
        }
        line[SHA_CHARS + 1] = '\0';
        (*files)[i] = (synced_t){.path = path, .sha = hash_text(line + 1), .line = start};
        if (i == *count) {
            ++*count;
        }
    }
    fclose(file);
    return ok;
}

static const synced_t *find_synced(const synced_t *files, size_t count, const char *path)
{
    uint64_t hash = hash_text(path);
    for (size_t i = 0; i < count; i++) {
        if (files[i].path == hash) {
            return &files[i];
        }
    }
    return NULL;
}


/** @return true if the path is safe to use on the drive */
static bool path_ok(const char *path)
{
    if (strlen(path) > PATH_BYTES || strncasecmp(path, "NETSTICK.", 9) == 0) {
        return false; // too long, or used by the stick itself
    }
    const char *part = path;
    for (const char *c = path;; c++) {
        if (*c == '/' || *c == '\0') {
            size_t length = (size_t)(c - part);
            if (length == 0 || part[length - 1] == '.') {
                return false; // also stops "." and ".."
            }
            if (*c == '\0') {
                return true;
            }
            part = c + 1;
        } else if ((uint8_t)*c < 0x20 || strchr("\\:*?\"<>|", *c)) {
            return false;
        }
    }
}

/**
 * Finish a rename from PART to the real name that was stopped by a power cut.
 * @param entry "<sha256> <path>"
 */
static void finish_rename(const char *entry)
{
    char full[FULL_SIZE];
    struct stat info;
    full_path(full, entry + SHA_CHARS + 1);
    bool part = stat(PART, &info) == 0;
    // If both exist with different data, the target is still the old version.
    if (part ? storage_remove_twin(full, PART) : stat(full, &info) == 0) {
        add_line("+%s\n", entry);
    }
}

void sync_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    if (!storage_ok()) {
        return;
    }
    // Clean up after a power cut.
    char *last = malloc(LINE_SIZE);
    struct stat info;
    storage_remove_twin(LIST, LIST_NEW);
    if (stat(LIST, &info) != 0 && read_list_end(LIST_NEW, last)) {
        rename(LIST_NEW, LIST);
        storage_hide(LIST_NAME);
    }
    unlink(LIST_NEW);
    read_list_end(LIST, last);
    if (last[0] == '*' && strlen(last) > SHA_CHARS + 2 && path_ok(last + SHA_CHARS + 2)) {
        finish_rename(last + 1);
    } else if (last[0] == '~') {
        char full[FULL_SIZE + 16];
        snprintf(full, sizeof full, STORAGE_MOUNT "/%.*s", (int)(sizeof full - sizeof STORAGE_MOUNT - 1), last + 1);
        unlink(full);
    }
    free(last);
    unlink(PART);
    unlink(MANIFEST);
    storage_space(&s_total, &s_free);
    s_report_due = true;
}

// ---- The file list from the server

typedef struct {
    int files;
    int poll_seconds;
    char revision[65];
} header_t;

static bool copy_text(char *to, size_t size, const cJSON *from)
{
    return cJSON_IsString(from) && from->valuestring[0] && strlcpy(to, from->valuestring, size) < size;
}

static bool parse_header(const char *line, header_t *header)
{
    cJSON *json = cJSON_Parse(line);
    const cJSON *version = cJSON_GetObjectItem(json, "netstick");
    const cJSON *files = cJSON_GetObjectItem(json, "files");
    const cJSON *poll = cJSON_GetObjectItem(json, "pollSeconds");
    bool ok = cJSON_IsNumber(version) && version->valueint == 1 && cJSON_IsNumber(files) && files->valueint >= 0 &&
              copy_text(header->revision, sizeof header->revision, cJSON_GetObjectItem(json, "revision"));
    if (ok) {
        header->files = files->valueint;
        header->poll_seconds = cJSON_IsNumber(poll) ? poll->valueint : 30;
    }
    cJSON_Delete(json);
    return ok;
}

static bool parse_file(const char *line, file_t *file)
{
    cJSON *json = cJSON_Parse(line);
    const cJSON *size = cJSON_GetObjectItem(json, "size");
    bool ok = copy_text(file->path, sizeof file->path, cJSON_GetObjectItem(json, "path")) &&
              copy_text(file->sha, sizeof file->sha, cJSON_GetObjectItem(json, "sha256")) && cJSON_IsNumber(size) &&
              size->valuedouble >= 0 && size->valuedouble < UINT32_MAX &&
              strspn(file->sha, "0123456789abcdef") == SHA_CHARS && path_ok(file->path);
    if (ok) {
        file->size = (uint32_t)size->valuedouble;
    }
    cJSON_Delete(json);
    return ok;
}

typedef struct {
    char line[256];
    size_t size;
    bool complete;
} first_line_t;

static bool receive_first_line(void *arg, const char *data, size_t size)
{
    first_line_t *first = arg;
    for (size_t i = 0; i < size && !first->complete; i++) {
        if (data[i] == '\n') {
            first->complete = true;
        } else if (first->size < sizeof first->line - 1) {
            first->line[first->size++] = data[i];
        }
    }
    return true;
}

typedef struct {
    FILE *file;
    uint32_t room; // bytes that may still come
} download_t;

static bool receive_file(void *arg, const char *data, size_t size)
{
    download_t *download = arg;
    if (size > download->room) {
        return false;
    }
    download->room -= size;
    return fwrite(data, 1, size, download->file) == size;
}

/**
 * Check the downloaded manifest.
 * @return Hashes of the paths, or NULL if the manifest is not complete or there is not enough memory
 */
static uint64_t *read_manifest(header_t *header, char *error, size_t error_size)
{
    strlcpy(error, "The file list from the server is not complete.", error_size);
    FILE *file = open_file(MANIFEST, "rb");
    if (!file) {
        return NULL;
    }
    char line[LINE_SIZE];
    uint64_t *paths = NULL;
    int count = 0;
    if (read_line(file, line) && parse_header(line, header)) {
        paths = malloc((size_t)(header->files + 1) * sizeof *paths);
        if (!paths) {
            strlcpy(error, "There are too many files for this stick.", error_size);
        }
        file_t entry;
        while (paths && count < header->files && read_line(file, line) && parse_file(line, &entry)) {
            paths[count++] = hash_text(entry.path);
        }
    }
    fclose(file);
    if (paths && count != header->files) {
        free(paths);
        return NULL;
    }
    return paths;
}

/** Replace the list of synced files with the files from the manifest. */
static bool save_list(const char *etag, const char *revision)
{
    FILE *from = open_file(MANIFEST, "rb");
    FILE *to = open_file(LIST_NEW, "wb");
    char line[LINE_SIZE];
    bool ok = from && to && read_line(from, line);
    file_t entry;
    while (ok && read_line(from, line)) {
        ok = parse_file(line, &entry) && fprintf(to, "+%s %s\n", entry.sha, entry.path) > 0;
    }
    if (ok) {
        ok = fprintf(to, "=%s %s\n", etag, revision) > 0;
    }
    if (from) {
        fclose(from);
    }
    if (to) {
        ok = close_file(to) && ok;
    }
    if (ok) {
        // After a power cut between these two lines, sync_init() uses LIST_NEW.
        unlink(LIST);
        ok = rename(LIST_NEW, LIST) == 0;
        storage_hide(LIST_NAME);
    }
    return ok;
}

// ---- Update the drive

/**
 * Remove a file or an empty folder.
 * FAT can store a long name in two places. A power cut can remove the first part only, and then a
 * file with a short name like "TULIP~1.PES" stays behind. So write down the short name first.
 * @return true if it doesn't exist anymore
 */
static bool remove_path(const char *full)
{
    char name[16];
    if (storage_short_name(full, name, sizeof name)) {
        const char *path = full + sizeof STORAGE_MOUNT;
        const char *slash = strrchr(path, '/');
        if (!add_line("~%.*s%s\n", slash ? (int)(slash + 1 - path) : 0, path, name)) {
            return false;
        }
    }
    return unlink(full) == 0 || errno == ENOENT;
}

static void remove_empty_folders(char *full)
{
    for (char *slash = strrchr(full, '/'); slash > full + strlen(STORAGE_MOUNT); slash = strrchr(full, '/')) {
        *slash = '\0';
        DIR *folder = opendir(full);
        bool empty = folder && !readdir(folder);
        if (folder) {
            closedir(folder);
        }
        if (!empty || !remove_path(full)) {
            break;
        }
    }
}

static int compare_hashes(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : x > y;
}

/** Remove synced files that are not in the manifest anymore. */
static bool remove_old(const synced_t *files, size_t count, const uint64_t *wanted, int wanted_count, int *removed)
{
    for (size_t i = 0; i < count; i++) {
        if (bsearch(&files[i].path, wanted, (size_t)wanted_count, sizeof *wanted, compare_hashes)) {
            continue;
        }
        char line[LINE_SIZE];
        FILE *file = fopen(LIST, "rb");
        bool found = file && fseek(file, files[i].line, SEEK_SET) == 0 && read_line(file, line);
        if (file) {
            fclose(file);
        }
        const char *path = line + SHA_CHARS + 2;
        if (!found || !path_ok(path)) {
            ESP_LOGE(TAG, "the list of synced files is damaged");
            continue;
        }
        char full[FULL_SIZE];
        full_path(full, path);
        if (!remove_path(full)) {
            return false;
        }
        remove_empty_folders(full);
        if (!add_line("-%s\n", path)) {
            return false;
        }
        ++*removed;
    }
    return true;
}

/**
 * Download a file to PART. Continues where it stopped if the connection is lost.
 * @return true if the file is complete
 */
static bool download(const file_t *file, char *error, size_t error_size)
{
    unlink(PART);
    char path[96];
    snprintf(path, sizeof path, "/api/device/files/%s", file->sha);
    uint32_t have = 0;
    for (int attempt = 0; attempt < 4; attempt++) {
        if (attempt > 0) {
            vTaskDelay(pdMS_TO_TICKS(2000));
        }
        download_t to = {.file = open_file(PART, have ? "ab" : "wb"), .room = file->size - have};
        if (!to.file) {
            strlcpy(error, "The stick can't write to its drive.", error_size);
            return false;
        }
        char range[32];
        snprintf(range, sizeof range, "bytes=%" PRIu32 "-", have);
        int status = client_send(&(client_request_t){
            .path = path,
            .header = have ? "Range" : NULL,
            .header_value = range,
            .want = have ? 206 : 200,
            .receive = receive_file,
            .arg = &to,
        });
        strlcpy(error, client_error(), error_size);
        if (!close_file(to.file)) {
            strlcpy(error, "The stick can't write to its drive.", error_size);
            return false;
        }
        have = file->size - to.room;
        if (have == file->size && (status == 200 || status == 206)) {
            if (file_matches(PART, file)) {
                return true;
            }
            snprintf(error, error_size, "%s arrived damaged.", file->path);
            have = 0;
        } else if (status >= 0) {
            return false; // the server refused, so trying again doesn't help
        }
    }
    return false;
}

typedef enum { FILE_SAME, FILE_ADDED, FILE_PROBLEM, FILE_STOP } result_t;

/**
 * Put one file on the drive.
 * @return FILE_PROBLEM if only this file has a problem, FILE_STOP if the sync can't continue
 */
static result_t update_file(const file_t *file, const synced_t *synced, char *error, size_t error_size)
{
    char full[FULL_SIZE];
    full_path(full, file->path);
    struct stat info;
    bool exists = stat(full, &info) == 0;
    if (synced && exists && synced->sha == hash_text(file->sha) && (uint32_t)info.st_size == file->size) {
        return FILE_SAME;
    }
    if (!synced && exists) {
        // The user put this file here. Don't overwrite it, unless it is the same file.
        if (!file_matches(full, file)) {
            snprintf(error, error_size, "%s is already on the stick and was not put there by NetStick", file->path);
            return FILE_PROBLEM;
        }
        return add_line("+%s %s\n", file->sha, file->path) ? FILE_SAME : FILE_STOP;
    }

    uint64_t total, room;
    storage_space(&total, &room);
    const uint64_t needed = (uint64_t)file->size + 64 * 1024; // some extra for folders and the lists
    if (room < needed && exists && room + (uint64_t)info.st_size >= needed) {
        exists = !remove_path(full);
        storage_space(&total, &room);
    }
    if (room < needed) {
        snprintf(error, error_size, "Not enough room for %s", file->path);
        return FILE_PROBLEM;
    }
    if (!download(file, error, error_size)) {
        unlink(PART);
        return FILE_STOP;
    }

    for (char *slash = strchr(full + sizeof STORAGE_MOUNT, '/'); slash; slash = strchr(slash + 1, '/')) {
        *slash = '\0';
        mkdir(full, 0777);
        *slash = '/';
    }
    if (exists && !remove_path(full)) {
        unlink(PART);
        snprintf(error, error_size, "The stick can't replace %s", file->path);
        return FILE_PROBLEM;
    }
    if (!add_line("*%s %s\n", file->sha, file->path)) {
        return FILE_STOP;
    }
    if (rename(PART, full) != 0) {
        ESP_LOGE(TAG, "can't rename to %s: %s", full, strerror(errno));
        unlink(PART);
        snprintf(error, error_size, "The stick can't save %s", file->path);
        return FILE_PROBLEM;
    }
    return add_line("+%s %s\n", file->sha, file->path) ? FILE_ADDED : FILE_STOP;
}

/**
 * Make the drive the same as the manifest. The stick has to have the drive.
 * @return true if everything is up to date
 */
static bool update_drive(header_t *header, char *error, size_t error_size)
{
    s_file_problem = false;
    strlcpy(error, "The stick can't write to its drive.", error_size);
    download_t to = {.file = open_file(MANIFEST, "wb"), .room = 8 * 1024 * 1024};
    if (!to.file) {
        return false;
    }
    int status = client_send(&(client_request_t){
        .path = "/api/device/manifest", .want = 200, .receive = receive_file, .arg = &to});
    char etag[sizeof s_etag];
    strlcpy(etag, client_etag(), sizeof etag);
    if (!close_file(to.file)) {
        return false;
    }
    if (status != 200) {
        strlcpy(error, client_error(), error_size);
        return false;
    }

    uint64_t *wanted = read_manifest(header, error, error_size);
    if (!wanted) {
        return false;
    }
    qsort(wanted, (size_t)header->files, sizeof *wanted, compare_hashes);
    synced_t *synced;
    size_t synced_count;
    int added = 0, removed = 0, problems = 0;
    bool ok = read_list(&synced, &synced_count, hash_text);
    if (!ok) {
        strlcpy(error, "There are too many files for this stick.", error_size);
    } else {
        // The ETag is not valid anymore once the drive changes.
        s_etag[0] = '\0';
        s_revision[0] = '\0';
        // Remove files first to make room for new ones.
        ok = remove_old(synced, synced_count, wanted, header->files, &removed);
        if (!ok) {
            strlcpy(error, "The stick can't write to its drive.", error_size);
        }
    }
    free(wanted);

    FILE *list = ok ? open_file(MANIFEST, "rb") : NULL;
    char line[LINE_SIZE];
    ok = list && read_line(list, line);
    file_t file;
    char problem[160];
    for (int i = 0; ok && i < header->files; i++) {
        strlcpy(problem, "The stick can't write to its drive.", sizeof problem);
        result_t result = read_line(list, line) && parse_file(line, &file)
                              ? update_file(&file, find_synced(synced, synced_count, file.path), problem, sizeof problem)
                              : FILE_STOP;
        if (result == FILE_ADDED) {
            added++;
            set_state(SYNC_UPDATING, "Updating: %d of %d files checked", i + 1, header->files);
        } else if (result != FILE_SAME) {
            // Show the first problem, but still sync the other files.
            if (problems++ == 0 || result == FILE_STOP) {
                strlcpy(error, problem, error_size);
            }
            ok = result != FILE_STOP;
        }
    }
    if (list) {
        fclose(list);
    }
    free(synced);
    s_file_problem = ok && problems > 0;
    ok = ok && problems == 0;
    if (ok) {
        ok = save_list(etag, header->revision);
        strlcpy(error, "The stick can't write to its drive.", error_size);
    }
    if (ok) {
        strlcpy(s_etag, etag, sizeof s_etag);
        strlcpy(s_revision, header->revision, sizeof s_revision);
    }
    ESP_LOGI(TAG, "%d added, %d removed, %d problems", added, removed, problems);
    return ok;
}

// ---- Talk to the server

/** Send the state of the drive to the server. */
static bool report(const char *error)
{
    cJSON *json = cJSON_CreateObject();
    if (error) {
        cJSON_AddNullToObject(json, "revision");
        cJSON_AddStringToObject(json, "error", error);
    } else {
        cJSON_AddStringToObject(json, "revision", s_revision);
        cJSON_AddNullToObject(json, "error");
    }
    cJSON_AddNumberToObject(json, "totalBytes", (double)s_total);
    cJSON_AddNumberToObject(json, "freeBytes", (double)s_free);
    cJSON_AddStringToObject(json, "firmware", esp_app_get_description()->version);
    char *body = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    int status = body ? client_send(&(client_request_t){.path = "/api/device/status", .body = body, .want = 204}) : -1;
    cJSON_free(body);
    return status == 204;
}

typedef struct {
    char text[512];
    size_t size;
} answer_t;

static bool receive_answer(void *arg, const char *data, size_t size)
{
    answer_t *answer = arg;
    if (answer->size + size >= sizeof answer->text) {
        return false;
    }
    memcpy(answer->text + answer->size, data, size);
    answer->size += size;
    answer->text[answer->size] = '\0';
    return true;
}

static void use_saved_server(void)
{
    char server[SERVER_MAX + 1], token[TOKEN_MAX + 1];
    settings_get(SET_SERVER, server, sizeof server);
    settings_get(SET_TOKEN, token, sizeof token);
    client_use(server, token);
}

/**
 * Pair with the server.
 * @return Seconds until the next try, or 0 when there is an answer
 */
static int pair(const char *code)
{
    char server[SERVER_MAX + 1];
    settings_get(SET_NEW_SERVER, server, sizeof server);
    set_state(SYNC_PAIRING, "Pairing with %s", server);

    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "code", code);
    cJSON_AddStringToObject(json, "board", CONFIG_NETSTICK_BOARD_NAME);
    cJSON_AddStringToObject(json, "firmware", esp_app_get_description()->version);
    char *body = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    answer_t answer = {0};
    client_use(server, "");
    int status = client_send(&(client_request_t){
        .path = "/api/device/pair", .body = body, .want = 200, .receive = receive_answer, .arg = &answer});
    cJSON_free(body);
    if (status < 0) {
        set_state(SYNC_PAIRING, "The stick can't reach %s. It will try again.", server);
        return 10;
    }

    json = status == 200 ? cJSON_Parse(answer.text) : NULL;
    char token[TOKEN_MAX + 1], name[NAME_MAX_LEN + 1];
    bool ok = copy_text(token, sizeof token, cJSON_GetObjectItem(json, "token"));
    if (!copy_text(name, sizeof name, cJSON_GetObjectItem(json, "name"))) {
        name[0] = '\0';
    }
    cJSON_Delete(json);
    settings_set(SET_NEW_CODE, NULL);
    ok = ok && settings_set(SET_SERVER, server) && settings_set(SET_NAME, name) && settings_set(SET_TOKEN, token);
    use_saved_server();
    if (!ok) {
        set_state(SYNC_NOT_PAIRED, "Pairing failed. %s", status == 200 ? "This is not a NetStick server." : client_error());
        return 0;
    }
    s_report_due = true;
    s_own_due = true;
    s_own_hash = 0;
    s_own_retry_at = 0;
    s_failed_revision[0] = '\0';
    set_state(SYNC_CONNECTING, "Paired as %s", name);
    return 0;
}

/** Remember a failed update, so that the stick doesn't take the drive away again and again. */
static void update_failed(const char *revision, const char *error)
{
    if (strcmp(revision, s_failed_revision) != 0) {
        strlcpy(s_failed_revision, revision, sizeof s_failed_revision);
        s_retry_seconds = RETRY_MIN_S;
    } else if (s_retry_seconds < RETRY_MAX_S) {
        s_retry_seconds *= 2;
    }
    // Trying again takes the drive away from the machine, and doesn't help until the user does something.
    const int seconds = s_file_problem ? RETRY_FILE_S : s_retry_seconds;
    s_retry_at = esp_timer_get_time() + seconds * 1000000LL;
    s_file_problem = false;
    set_state(SYNC_FAILED, "%s", error);
    report(error);
}

/**
 * Wait until the machine doesn't use the drive.
 * @return false if the machine is still using it after one poll
 */
static bool wait_for_machine(void)
{
    const int64_t idle_ms = CONFIG_NETSTICK_IDLE_SECONDS * 1000;
    const int64_t give_up = esp_timer_get_time() + (s_poll_seconds + CONFIG_NETSTICK_IDLE_SECONDS) * 1000000LL;
    while (storage_idle_ms() < idle_ms) {
        if (s_state != SYNC_WAITING) {
            set_state(SYNC_WAITING, "There are changes. The stick waits until the machine stops using the drive.");
        }
        if (esp_timer_get_time() > give_up) {
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    return true;
}

// ---- The user's own files

#define OWN_MAX_FILES 2000
#define OWN_MAX_BYTES (1000 * 1000)

typedef struct {
    synced_t *synced;
    size_t synced_count;
    uint32_t writes; // storage_writes() at the start
    int files;
    int more;        // files that don't fit in the list
    size_t bytes;
    uint64_t hash;
    bool send;       // send the list, or only make the hash
    char buffer[1024];
    size_t buffered;
} own_t;

static bool own_flush(own_t *own)
{
    bool ok = own->buffered == 0 || client_write(own->buffer, own->buffered);
    own->buffered = 0;
    return ok;
}

static bool own_line(own_t *own, const char *line)
{
    const size_t size = strlen(line);
    own->bytes += size;
    own->hash = (own->hash ^ hash_text(line)) * 0x100000001b3;
    if (!own->send) {
        return true;
    }
    if (size > sizeof own->buffer - own->buffered && !own_flush(own)) {
        return false;
    }
    if (size > sizeof own->buffer) {
        return client_write(line, size);
    }
    memcpy(own->buffer + own->buffered, line, size);
    own->buffered += size;
    return true;
}

/** Add a file to the list, unless the stick put it on the drive. */
static bool own_file(void *arg, const char *path, uint32_t size)
{
    own_t *own = arg;
    if (storage_writes() != own->writes) {
        return false;
    }
    const uint64_t hash = hash_any_case(path);
    for (size_t i = 0; i < own->synced_count; i++) {
        if (own->synced[i].path == hash) {
            return true;
        }
    }
    if (own->more > 0 || own->files == OWN_MAX_FILES) {
        own->more++;
        return true;
    }
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "path", path);
    cJSON_AddNumberToObject(json, "size", size);
    char *text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (!text) {
        return false;
    }
    bool ok = true;
    if (own->bytes + strlen(text) + 1 > OWN_MAX_BYTES) {
        own->more++;
    } else {
        own->files++;
        ok = own_line(own, text) && own_line(own, "\n");
    }
    cJSON_free(text);
    return ok;
}

/**
 * Make the list, and send it if own->send is set.
 * @return false if the list is not complete
 */
static bool own_list(void *arg)
{
    own_t *own = arg;
    own->files = 0;
    own->more = 0;
    own->bytes = 0;
    own->hash = 0;
    own->buffered = 0;
    if (!storage_list(own_file, own)) {
        return false;
    }
    char end[64];
    snprintf(end, sizeof end, "{\"files\":%d,\"more\":%d}\n", own->files, own->more);
    return own_line(own, end) && storage_writes() == own->writes && (!own->send || own_flush(own));
}

/** Tell the server which files the user put on the drive, if that changed. */
static void send_own_files(void)
{
    if ((!s_own_due && storage_writes() == s_own_writes) || esp_timer_get_time() < s_own_retry_at) {
        return;
    }
    own_t *own = calloc(1, sizeof *own);
    if (!own) {
        return;
    }
    own->writes = storage_writes();
    if (!storage_borrow()) {
        free(own);
        return;
    }
    // Make the list twice, because there is not enough memory to keep a long list.
    int status = 0;
    bool sent = false;
    if (read_list(&own->synced, &own->synced_count, hash_any_case) && own_list(own)) {
        sent = own->hash == s_own_hash;
        if (!sent) {
            const uint64_t hash = own->hash;
            own->send = true;
            status = client_send(&(client_request_t){
                .path = "/api/device/own-files", .send = own_list, .send_size = own->bytes, .want = 204, .arg = own});
            sent = status == 204 && own->hash == hash;
            if (sent) {
                s_own_hash = hash;
                ESP_LOGI(TAG, "sent a list of %d own files, %d more", own->files, own->more);
            }
        }
    }
    storage_return();
    if (sent) {
        s_own_due = false;
        s_own_writes = own->writes;
    } else if (status > 0) {
        s_own_retry_at = esp_timer_get_time() + 3600 * 1000000LL; // an older server doesn't know this request
    } else if (status < 0 && storage_writes() == own->writes) {
        s_own_retry_at = esp_timer_get_time() + 300 * 1000000LL;
    }
    free(own->synced);
    free(own);
}

/**
 * Ask the server for changes and update the drive if there are any.
 * @return false if the server can't be reached or doesn't know this stick
 */
static bool sync_once(void)
{
    static bool waiting_reported;
    first_line_t first = {0};
    int status = client_send(&(client_request_t){
        .path = "/api/device/manifest",
        .header = s_etag[0] ? "If-None-Match" : NULL,
        .header_value = s_etag,
        .want = 200,
        .receive = receive_first_line,
        .arg = &first,
    });
    if (status == 304) {
        if (s_report_due && report(NULL)) {
            s_report_due = false;
        }
        if (s_state != SYNC_OK) {
            set_state(SYNC_OK, "Up to date");
        }
        return true;
    }
    if (status == 401) {
        // Keep asking, because the user can undo this in the dashboard.
        if (s_state != SYNC_REMOVED) {
            set_state(SYNC_REMOVED, "The server doesn't know this stick anymore. Pair it again.");
        }
        s_failed_revision[0] = '\0';
        s_report_due = true;
        s_own_due = true;
        s_own_hash = 0;
        return false;
    }
    if (status != 200) {
        if (s_state != SYNC_OFFLINE) {
            set_state(SYNC_OFFLINE, "%s", client_error());
        }
        return false;
    }
    header_t header;
    if (!parse_header(first.line, &header)) {
        set_state(SYNC_OFFLINE, "The server sent something the stick doesn't understand.");
        return false;
    }
    s_poll_seconds = header.poll_seconds < 5 ? 5 : header.poll_seconds > 3600 ? 3600 : header.poll_seconds;
    if (strcmp(header.revision, s_failed_revision) == 0 && esp_timer_get_time() < s_retry_at) {
        return true;
    }
    if (!storage_ok()) {
        update_failed(header.revision, "The stick can't read its SD card. Format it as FAT32.");
        return true;
    }
    if (!wait_for_machine()) {
        if (!waiting_reported) {
            waiting_reported = report("There are changes. The stick waits until the machine stops using the drive.");
        }
        return true;
    }
    waiting_reported = false;

    set_state(SYNC_UPDATING, "Updating");
    if (!storage_take()) {
        update_failed(header.revision, "The stick can't read its drive.");
        return true;
    }
    char error[160];
    bool ok = update_drive(&header, error, sizeof error);
    unlink(MANIFEST);
    storage_space(&s_total, &s_free);
    storage_give(true);
    s_own_due = true;
    if (!ok) {
        update_failed(header.revision, error);
        return true;
    }
    s_failed_revision[0] = '\0';
    set_state(SYNC_OK, "Up to date");
    s_report_due = !report(NULL);
    return true;
}

static void sync_task(void *arg)
{
    use_saved_server();
    for (;;) {
        int wait = 1;
        if (net_state() == NET_ONLINE) {
            char code[CODE_MAX + 1], token[TOKEN_MAX + 1];
            if (settings_get(SET_NEW_CODE, code, sizeof code)) {
                wait = pair(code);
            } else if (!settings_get(SET_TOKEN, token, sizeof token)) {
                if (s_state != SYNC_NOT_PAIRED) {
                    set_state(SYNC_NOT_PAIRED, "Enter the server address and a pairing code.");
                }
                wait = 60;
            } else {
                if (sync_once()) {
                    send_own_files();
                }
                wait = s_poll_seconds;
            }
        } else {
            client_close();
        }
        if (wait > 0) {
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(wait * 1000));
        }
    }
}

void sync_start(void)
{
    xTaskCreate(sync_task, "sync", 16 * 1024, NULL, 4, &s_task);
}

void sync_now(void)
{
    s_retry_at = 0;
    if (s_task) {
        xTaskNotifyGive(s_task);
    }
}
