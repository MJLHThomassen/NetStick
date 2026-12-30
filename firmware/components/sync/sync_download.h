#ifndef SYNC_DOWNLOAD_H
#define SYNC_DOWNLOAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "sync_error.h"
#include "sync_file.h"

/**
 * @brief The file on the drive that gets the data.
 */
typedef struct sync_download_target_s
{
    FILE* file;
    uint32_t room; // the number of bytes that may still come
} sync_download_target_t;

/**
 * @brief Write a part of an answer to the drive. Use this as "receive" in a request.
 *
 * @param[in] argument A sync_download_target_t
 * @param[in] data The bytes
 * @param[in] size Number of bytes
 *
 * @return false if there are too many bytes, or if the drive is full
 */
bool sync_download_receive(void* argument, const char* data, size_t size);

/**
 * @brief Download a file to SYNC_PATH_DOWNLOAD.
 *
 * Continues where it stopped if the connection is lost.
 *
 * @param[in] file The file
 * @param[out] error Gets the reason if it doesn't work
 *
 * @return true if the file is complete and has the right data
 */
bool sync_download_run(const sync_file_t* file, sync_error_t* error);

#endif // SYNC_DOWNLOAD_H
