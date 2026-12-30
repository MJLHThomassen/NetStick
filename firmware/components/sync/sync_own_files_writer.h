#ifndef SYNC_OWN_FILES_WRITER_H
#define SYNC_OWN_FILES_WRITER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sync_list.h"

#define SYNC_OWN_FILES_WRITER_BUFFER_SIZE 1024

/**
 * @brief Everything that is needed to make the list. Set "synced" and "write_count" first.
 */
typedef struct sync_own_files_writer_s
{
    sync_list_t synced;   // the files that the stick put on the drive, with hashes for any case
    uint32_t write_count; // usb_drive_get_write_count() at the start

    // The result.
    int file_count;     // files in the list
    int left_out_count; // files that don't fit in the list
    size_t size;        // of the list, in bytes
    uint64_t hash;      // of the list

    // Used while the list is made.
    bool is_sending; // send the list, or only measure it
    char buffer[SYNC_OWN_FILES_WRITER_BUFFER_SIZE];
    size_t buffer_length;
} sync_own_files_writer_t;

/**
 * @brief Make the list without sending it, to get its size and hash.
 *
 * @param[in,out] writer The writer
 *
 * @return false if it doesn't work, or if the machine wrote to the drive in the meantime
 */
bool sync_own_files_writer_measure(sync_own_files_writer_t* writer);

/**
 * @brief Make the list and send it to the server. Use this as "send" in a request.
 *
 * @param[in] argument A sync_own_files_writer_t
 *
 * @return false if it doesn't work, or if the machine wrote to the drive in the meantime
 */
bool sync_own_files_writer_send(void* argument);

#endif // SYNC_OWN_FILES_WRITER_H
