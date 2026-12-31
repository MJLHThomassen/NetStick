#include "firmware_update_image.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <esp_app_desc.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <psa/crypto.h>

#include "firmware_update_signature.h"

#define BUFFER_SIZE 4096
#define HASH_SIZE   32
#define NO_HANDLE   0

static firmware_update_image_t s_image; // the firmware that is being written
static esp_ota_handle_t s_handle = NO_HANDLE;
static uint32_t s_written;

// ---- Check if it may be installed

/**
 * @brief Turn "1.2.3" into one number, so that versions can be compared.
 *
 * @return The number, or -1 if it is not a version
 */
static int64_t parse_version(const char* text)
{
    unsigned int major;
    unsigned int minor;
    unsigned int patch;
    char rest;

    if (sscanf(text, "%u.%u.%u%c", &major, &minor, &patch, &rest) != 3 || major > UINT16_MAX ||
        minor > UINT16_MAX || patch > UINT16_MAX)
    {
        return -1;
    }

    return (int64_t)major << 32 | minor << 16 | patch;
}

bool firmware_update_image_is_new(const char* version)
{
    return parse_version(version) > parse_version(esp_app_get_description()->version);
}

const char* firmware_update_image_check(const firmware_update_image_t* image)
{
    if (!firmware_update_signature_is_right(image))
    {
        return "This firmware is not from NetStick, or it is for another board.";
    }

    if (!firmware_update_image_is_new(image->version))
    {
        return "This firmware is not newer than the one on the stick.";
    }

    const esp_partition_t* slot = esp_ota_get_next_update_partition(NULL);
    if (slot == NULL || image->size > slot->size)
    {
        return "This firmware doesn't fit on the stick.";
    }

    return NULL;
}

// ---- Check if it is complete

static bool add_slot_to_hash(uint32_t total_size, uint8_t* buffer, psa_hash_operation_t* operation)
{
    const esp_partition_t* slot = esp_ota_get_next_update_partition(NULL);

    for (uint32_t offset = 0; offset < total_size; offset += BUFFER_SIZE)
    {
        uint32_t left = total_size - offset;
        size_t size = left < BUFFER_SIZE ? left : BUFFER_SIZE;

        if (esp_partition_read(slot, offset, buffer, size) != ESP_OK ||
            psa_hash_update(operation, buffer, size) != PSA_SUCCESS)
        {
            return false;
        }
    }

    return true;
}

/**
 * @brief Get the SHA-256 of what is in the slot.
 *
 * @param[in] size The number of bytes to read
 * @param[out] sha Gets the SHA-256 as hex letters
 *
 * @return true if it worked
 */
static bool get_slot_sha(uint32_t size, char sha[FIRMWARE_UPDATE_SHA_SIZE])
{
    uint8_t* buffer = malloc(BUFFER_SIZE);
    if (buffer == NULL)
    {
        return false;
    }

    psa_hash_operation_t operation = PSA_HASH_OPERATION_INIT;
    uint8_t hash[HASH_SIZE];
    size_t hash_size;
    bool ok = psa_crypto_init() == PSA_SUCCESS &&
              psa_hash_setup(&operation, PSA_ALG_SHA_256) == PSA_SUCCESS &&
              add_slot_to_hash(size, buffer, &operation) &&
              psa_hash_finish(&operation, hash, sizeof(hash), &hash_size) == PSA_SUCCESS;
    psa_hash_abort(&operation); // frees the memory
    free(buffer);

    for (int i = 0; ok && i < HASH_SIZE; i++)
    {
        snprintf(&sha[i * 2], 3, "%02x", hash[i]);
    }
    return ok;
}

bool firmware_update_image_is_complete(const firmware_update_image_t* image)
{
    char sha[FIRMWARE_UPDATE_SHA_SIZE];
    return get_slot_sha(image->size, sha) && strcmp(sha, image->sha) == 0;
}

// ---- Write it

static void stop_writing(void)
{
    if (s_handle != NO_HANDLE)
    {
        esp_ota_abort(s_handle);
        s_handle = NO_HANDLE;
    }
}

bool firmware_update_image_open(const firmware_update_image_t* image, uint32_t* written)
{
    bool can_continue = s_handle != NO_HANDLE && strcmp(image->sha, s_image.sha) == 0;

    if (!can_continue)
    {
        stop_writing();
        s_written = 0;
        s_image = *image;

        // This erases the slot in small steps. Erasing all of it at once would stop the USB drive
        // for seconds.
        const esp_partition_t* slot = esp_ota_get_next_update_partition(NULL);
        if (esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &s_handle) != ESP_OK)
        {
            s_handle = NO_HANDLE;
            return false;
        }
    }

    *written = s_written;
    return true;
}

bool firmware_update_image_write(const void* data, size_t size)
{
    if (size > s_image.size - s_written)
    {
        return false;
    }

    if (esp_ota_write(s_handle, data, size) != ESP_OK)
    {
        stop_writing(); // a part may be written, so start again next time
        return false;
    }

    s_written += size;
    return true;
}

int firmware_update_image_get_percent(void)
{
    uint32_t size = s_image.size;
    return size > 0 ? (int)((uint64_t)s_written * 100 / size) : 0;
}

uint32_t firmware_update_image_get_written(void)
{
    return s_written;
}

bool firmware_update_image_finish(void)
{
    if (s_handle == NO_HANDLE)
    {
        return false;
    }

    // This also checks if it is firmware that can start.
    bool ok = s_written == s_image.size && esp_ota_end(s_handle) == ESP_OK;
    if (s_written != s_image.size)
    {
        esp_ota_abort(s_handle);
    }

    s_handle = NO_HANDLE;
    return ok && firmware_update_image_is_complete(&s_image);
}
