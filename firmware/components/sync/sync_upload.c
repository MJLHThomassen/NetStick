#include "sync_upload.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "server_client.h"
#include "storage.h"
#include "storage_files.h"
#include "storage_path.h"
#include "sync_move.h"
#include "usb_drive.h"

#define PART_SIZE 4096

/**
 * @brief The file that is being sent.
 */
typedef struct upload_s
{
    const char* full_path;
    uint32_t size;
    uint32_t write_count; // usb_drive_get_write_count() at the start
    sync_upload_progress_t progress;
} upload_t;

/**
 * @brief Check if the machine wrote something. Then what we read can be wrong.
 */
static bool has_machine_written(const upload_t* upload)
{
    return usb_drive_get_write_count() != upload->write_count;
}

/**
 * @brief Send the file in parts.
 */
static bool send_parts(const upload_t* upload, FILE* file, char* part)
{
    uint32_t sent = 0;

    while (sent < upload->size)
    {
        size_t left = upload->size - sent;
        size_t size = left < PART_SIZE ? left : PART_SIZE;

        if (fread(part, 1, size, file) != size || has_machine_written(upload) ||
            !server_client_write(part, size))
        {
            return false;
        }

        sent += size;
        if (upload->progress != NULL)
        {
            upload->progress(sent, upload->size);
        }
    }

    return true;
}

/**
 * @brief Send the file as the body of a request. See server_client_send_t.
 */
static bool send_file(void* argument)
{
    const upload_t* upload = argument;
    FILE* file = fopen(upload->full_path, "rb");
    char* part = malloc(PART_SIZE);

    bool ok = file != NULL && part != NULL && send_parts(upload, file, part);

    free(part);
    if (file != NULL)
    {
        fclose(file);
    }
    return ok;
}

/**
 * @brief Find the file on the drive.
 *
 * @param[in] path The path
 * @param[out] full_path Gets the full path. Has room for SYNC_MOVE_PATH_SIZE bytes.
 * @param[out] size Gets the size of the file
 *
 * @return false if there is no such file
 */
static bool find_file(const char* path, char* full_path, uint32_t* size)
{
    if (!storage_path_is_safe(path) ||
        snprintf(full_path, SYNC_MOVE_PATH_SIZE, STORAGE_FOLDER "/%s", path) >= SYNC_MOVE_PATH_SIZE)
    {
        return false;
    }

    struct stat info;
    if (!storage_files_is_exact_path(full_path) || stat(full_path, &info) != 0 ||
        !S_ISREG(info.st_mode))
    {
        return false;
    }

    *size = (uint32_t)info.st_size;
    return true;
}

/**
 * @brief Send the file, and find out what the answer means.
 */
static sync_upload_result_t send_request(upload_t* upload, const char* url_path, char* message)
{
    const server_client_request_t request = {
        .path = url_path,
        .send = send_file,
        .send_size = upload->size,
        .send_type = SERVER_CLIENT_TYPE_FILE,
        .expected_status = SERVER_CLIENT_NO_CONTENT,
        .argument = upload,
    };
    int status = server_client_send(&request);

    if (status == SERVER_CLIENT_NO_CONTENT)
    {
        return SYNC_UPLOAD_OK;
    }

    if (status == SERVER_CLIENT_NO_ANSWER && has_machine_written(upload))
    {
        return SYNC_UPLOAD_BUSY;
    }

    strlcpy(message, server_client_get_error(), SYNC_MESSAGE_SIZE);
    switch (status)
    {
        case SERVER_CLIENT_NO_ANSWER:
            return SYNC_UPLOAD_LOST;

        case SERVER_CLIENT_CONFLICT:
            return SYNC_UPLOAD_EXISTS;

        case SERVER_CLIENT_NOT_FOUND:
            strlcpy(
                message, "The server can't receive this. Update the server.", SYNC_MESSAGE_SIZE
            );
            return SYNC_UPLOAD_FAILED;

        default:
            return SYNC_UPLOAD_FAILED;
    }
}

sync_upload_result_t sync_upload_run(
    const char* path, const char* url_path, sync_upload_progress_t progress, char* message
)
{
    message[0] = '\0';

    upload_t upload = {.write_count = usb_drive_get_write_count(), .progress = progress};
    if (!storage_borrow())
    {
        return SYNC_UPLOAD_BUSY;
    }

    char full_path[SYNC_MOVE_PATH_SIZE];
    upload.full_path = full_path;

    sync_upload_result_t result = SYNC_UPLOAD_FAILED;
    if (find_file(path, full_path, &upload.size))
    {
        result = send_request(&upload, url_path, message);
    }
    else
    {
        strlcpy(message, "This file isn't on the stick anymore.", SYNC_MESSAGE_SIZE);
    }

    storage_return();
    return result;
}
