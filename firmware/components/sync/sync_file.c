#include "sync_file.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <esp_log.h>
#include <psa/crypto.h>

#define BUFFER_SIZE    4096
#define SHA_BYTE_COUNT (SYNC_FILE_SHA_LENGTH / 2)

static const char* TAG = "sync_file";

FILE* sync_file_open(const char* full_path, const char* mode)
{
    FILE* file = fopen(full_path, mode);

    if (file != NULL)
    {
        setvbuf(file, NULL, _IOFBF, BUFFER_SIZE);
    }
    else if (errno != ENOENT) // ENOENT: the file doesn't exist
    {
        ESP_LOGE(TAG, "can't open %s: %s", full_path, strerror(errno));
    }

    return file;
}

bool sync_file_close(FILE* file)
{
    bool is_written = !ferror(file) && fflush(file) == 0 && fsync(fileno(file)) == 0;
    bool is_closed = fclose(file) == 0;

    if (!is_written || !is_closed)
    {
        ESP_LOGE(TAG, "can't write to the drive: %s", strerror(errno));
        return false;
    }

    return true;
}

bool sync_file_read_line(FILE* file, char* line)
{
    if (fgets(line, SYNC_FILE_LINE_SIZE, file) == NULL)
    {
        return false;
    }

    size_t length = strlen(line);
    if (length == 0 || line[length - 1] != '\n')
    {
        return false;
    }

    line[length - 1] = '\0';
    return true;
}

/**
 * @brief Add all data of a file to a SHA-256.
 */
static bool add_file_to_sha(FILE* file, uint8_t* buffer, psa_hash_operation_t* operation)
{
    size_t size = fread(buffer, 1, BUFFER_SIZE, file);

    while (size > 0)
    {
        if (psa_hash_update(operation, buffer, size) != PSA_SUCCESS)
        {
            return false;
        }
        size = fread(buffer, 1, BUFFER_SIZE, file);
    }

    return !ferror(file);
}

/**
 * @brief Calculate the SHA-256 of a file.
 *
 * @param[in] file The file
 * @param[out] buffer Memory to work with, of BUFFER_SIZE bytes
 * @param[out] sha Gets the SHA-256 as text
 *
 * @return true if it worked
 */
static bool calculate_sha(FILE* file, uint8_t* buffer, char* sha)
{
    psa_hash_operation_t operation = PSA_HASH_OPERATION_INIT;
    uint8_t bytes[SHA_BYTE_COUNT];
    size_t byte_count;

    bool ok = psa_crypto_init() == PSA_SUCCESS &&
              psa_hash_setup(&operation, PSA_ALG_SHA_256) == PSA_SUCCESS &&
              add_file_to_sha(file, buffer, &operation) &&
              psa_hash_finish(&operation, bytes, sizeof(bytes), &byte_count) == PSA_SUCCESS;
    psa_hash_abort(&operation); // frees the memory

    if (!ok)
    {
        return false;
    }

    for (int i = 0; i < SHA_BYTE_COUNT; i++)
    {
        snprintf(&sha[i * 2], 3, "%02x", bytes[i]);
    }

    return true;
}

bool sync_file_get_sha(const char* full_path, char* sha)
{
    FILE* file = fopen(full_path, "rb");
    if (file == NULL)
    {
        return false;
    }

    uint8_t* buffer = malloc(BUFFER_SIZE);
    if (buffer == NULL)
    {
        fclose(file);
        return false;
    }

    setvbuf(file, NULL, _IONBF, 0); // we have our own buffer
    bool ok = calculate_sha(file, buffer, sha);

    free(buffer);
    fclose(file);
    return ok;
}

bool sync_file_matches(const char* full_path, const sync_file_t* expected)
{
    struct stat info;
    if (stat(full_path, &info) != 0 || !S_ISREG(info.st_mode) ||
        (uint32_t)info.st_size != expected->size)
    {
        return false;
    }

    char sha[SYNC_FILE_SHA_LENGTH + 1];
    return sync_file_get_sha(full_path, sha) && strcmp(sha, expected->sha) == 0;
}
