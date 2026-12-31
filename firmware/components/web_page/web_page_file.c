#include "web_page_file.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "storage_files.h"
#include "storage_path.h"
#include "sync_own_change.h"
#include "usb_drive.h"
#include "web_page_change.h"
#include "web_page_drive.h"
#include "web_page_json.h"
#include "web_page_url.h"

#define BUFFER_SIZE    8192
#define FULL_PATH_SIZE (sizeof(STORAGE_FOLDER "/") + SYNC_OWN_CHANGE_PATH_SIZE)
#define EXTRA_ROOM     (64 * 1024) // keep this free, for folders and for the stick's own files

/**
 * @brief Read the path from the address and check it. Sends an error if it is wrong.
 */
static bool receive_path(httpd_req_t* request, char* path)
{
    if (web_page_url_get_path(request, path, SYNC_OWN_CHANGE_PATH_SIZE) &&
        storage_path_is_safe(path))
    {
        return true;
    }

    web_page_change_send_result(request, SYNC_OWN_CHANGE_BAD_NAME);
    return false;
}

// ---- Send a file to the browser

/**
 * @brief Send the data of a file.
 *
 * @return false if it stopped early
 */
static bool send_data(httpd_req_t* request, FILE* file, char* buffer)
{
    const uint32_t write_count = usb_drive_get_write_count();
    size_t size = fread(buffer, 1, BUFFER_SIZE, file);

    while (size > 0)
    {
        bool has_machine_written = usb_drive_get_write_count() != write_count;
        if (has_machine_written || httpd_resp_send_chunk(request, buffer, (ssize_t)size) != ESP_OK)
        {
            return false;
        }
        size = fread(buffer, 1, BUFFER_SIZE, file);
    }

    return !ferror(file) && httpd_resp_send_chunk(request, NULL, 0) == ESP_OK;
}

static esp_err_t send_file(httpd_req_t* request, const char* path)
{
    char full_path[FULL_PATH_SIZE];
    snprintf(full_path, sizeof(full_path), STORAGE_FOLDER "/%s", path);

    FILE* file = fopen(full_path, "rb");
    if (file == NULL)
    {
        return web_page_change_send_result(request, SYNC_OWN_CHANGE_NOT_FOUND);
    }

    httpd_resp_set_type(request, "application/octet-stream");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff");

    setvbuf(file, NULL, _IONBF, 0); // we have our own buffer
    char* buffer = malloc(BUFFER_SIZE);
    bool ok = buffer != NULL && send_data(request, file, buffer);

    free(buffer);
    fclose(file);
    return ok ? ESP_OK : ESP_FAIL; // ESP_FAIL closes the connection, so the browser sees an error
}

esp_err_t web_page_file_handle_get(httpd_req_t* request)
{
    char path[SYNC_OWN_CHANGE_PATH_SIZE];
    if (!receive_path(request, path))
    {
        return ESP_OK; // the error is already sent
    }

    web_page_drive_result_t result = web_page_drive_begin_read();
    if (result != WEB_PAGE_DRIVE_OK)
    {
        return web_page_drive_send_error(request, result);
    }

    esp_err_t sent = send_file(request, path);
    web_page_drive_end_read();
    return sent;
}

// ---- Save a file from the browser

static bool has_room(size_t size)
{
    uint64_t total_bytes;
    uint64_t free_bytes;
    storage_files_get_space(&total_bytes, &free_bytes);
    return free_bytes >= (uint64_t)size + EXTRA_ROOM;
}

/**
 * @brief Receive the data and write it to a file.
 *
 * @return false if the connection is lost, or if the file can't be written
 */
static bool receive_data(httpd_req_t* request, FILE* file, char* buffer)
{
    size_t left = request->content_len;

    while (left > 0)
    {
        size_t wanted = left < BUFFER_SIZE ? left : BUFFER_SIZE;
        int size = httpd_req_recv(request, buffer, wanted);
        if (size <= 0 || fwrite(buffer, 1, (size_t)size, file) != (size_t)size)
        {
            return false;
        }
        left -= (size_t)size;
    }

    return true;
}

/**
 * @brief Save the upload with a temporary name.
 */
static bool save_upload(httpd_req_t* request)
{
    FILE* file = fopen(SYNC_OWN_CHANGE_UPLOAD, "wb");
    if (file == NULL)
    {
        return false;
    }

    setvbuf(file, NULL, _IOFBF, BUFFER_SIZE);
    char* buffer = malloc(BUFFER_SIZE);
    bool is_written = buffer != NULL && receive_data(request, file, buffer) && fflush(file) == 0 &&
                      fsync(fileno(file)) == 0;

    free(buffer);
    bool is_closed = fclose(file) == 0;
    return is_written && is_closed;
}

/**
 * @brief Save the file. The stick has the drive now.
 *
 * @param[out] changed Gets true if something on the drive changed
 */
static esp_err_t receive_file(httpd_req_t* request, const char* path, bool* changed)
{
    // Check this first, so that the user doesn't wait for an upload that can't work.
    sync_own_change_result_t result = sync_own_change_check_new(path);
    if (result != SYNC_OWN_CHANGE_OK)
    {
        return web_page_change_send_result(request, result);
    }

    if (!has_room(request->content_len))
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_FULL, "There is not enough room on the stick."
        );
    }

    *changed = true;
    if (!save_upload(request))
    {
        unlink(SYNC_OWN_CHANGE_UPLOAD);
        return ESP_FAIL; // closes the connection
    }

    result = sync_own_change_add_upload(path);
    if (result != SYNC_OWN_CHANGE_OK)
    {
        unlink(SYNC_OWN_CHANGE_UPLOAD);
    }

    return web_page_change_send_result(request, result);
}

esp_err_t web_page_file_handle_put(httpd_req_t* request)
{
    char path[SYNC_OWN_CHANGE_PATH_SIZE];
    if (!receive_path(request, path))
    {
        return ESP_OK; // the error is already sent
    }

    web_page_drive_result_t result = web_page_drive_begin_change();
    if (result != WEB_PAGE_DRIVE_OK)
    {
        return web_page_drive_send_error(request, result);
    }

    bool changed = false;
    esp_err_t sent = receive_file(request, path, &changed);
    web_page_drive_end_change(changed);
    return sent;
}
