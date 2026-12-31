#include "web_page_media.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "storage.h"
#include "storage_path.h"
#include "sync_own_change.h"
#include "usb_drive.h"
#include "web_page_access.h"
#include "web_page_change.h"
#include "web_page_drive.h"
#include "web_page_json.h"
#include "web_page_range.h"
#include "web_page_url.h"

#define BUFFER_SIZE    8192
#define HEAD_SIZE      320
#define FULL_PATH_SIZE (sizeof(STORAGE_FOLDER "/") + SYNC_OWN_CHANGE_PATH_SIZE)

typedef struct media_type_s
{
    const char* extension;
    const char* type; // tells the browser what it is
} media_type_t;

// page/kinds.js has the same list.
static const media_type_t TYPES[] = {
    {".mp3", "audio/mpeg"},
    {".wav", "audio/wav"},
    {".ogg", "audio/ogg"},
    {".oga", "audio/ogg"},
    {".opus", "audio/ogg"},
    {".m4a", "audio/mp4"},
    {".aac", "audio/aac"},
    {".flac", "audio/flac"},
    {".weba", "audio/webm"},
    {".mp4", "video/mp4"},
    {".m4v", "video/mp4"},
    {".mov", "video/mp4"}, // most of them can play like this
    {".webm", "video/webm"},
    {".ogv", "video/ogg"},
};

/**
 * @brief Find the type of a sound or video.
 *
 * @return The type, or NULL if the file is something else
 */
static const char* get_type(const char* path)
{
    const char* extension = strrchr(path, '.');

    for (size_t i = 0; extension != NULL && i < sizeof(TYPES) / sizeof(TYPES[0]); i++)
    {
        if (strcasecmp(extension, TYPES[i].extension) == 0)
        {
            return TYPES[i].type;
        }
    }

    return NULL;
}

static bool send_all(httpd_req_t* request, const char* data, size_t size)
{
    while (size > 0)
    {
        int sent = httpd_send(request, data, size);
        if (sent <= 0)
        {
            return false;
        }
        data += sent;
        size -= (size_t)sent;
    }

    return true;
}

/**
 * @brief Send the first lines of the answer.
 *
 * The normal functions of the web server can't tell the size before they send the data in pieces.
 * Safari needs the size.
 */
static bool send_head(
    httpd_req_t* request, const char* type, const web_page_range_t* range, long file_size
)
{
    char head[HEAD_SIZE];
    int length = snprintf(
        head,
        sizeof(head),
        "HTTP/1.1 %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %ld\r\n"
        "Accept-Ranges: bytes\r\n"
        "Cache-Control: no-store\r\n"
        "X-Content-Type-Options: nosniff\r\n",
        range->is_whole_file ? "200 OK" : "206 Partial Content",
        type,
        range->size
    );

    if (!range->is_whole_file)
    {
        length += snprintf(
            &head[length],
            sizeof(head) - (size_t)length,
            "Content-Range: bytes %ld-%ld/%ld\r\n",
            range->first,
            range->first + range->size - 1,
            file_size
        );
    }

    return send_all(request, head, (size_t)length) && send_all(request, "\r\n", 2);
}

/**
 * @brief Send the data of a part.
 *
 * @return false if it stopped early
 */
static bool send_data(httpd_req_t* request, FILE* file, char* buffer, const web_page_range_t* range)
{
    const uint32_t write_count = usb_drive_get_write_count();
    long left = range->size;

    if (fseek(file, range->first, SEEK_SET) != 0)
    {
        return false;
    }

    while (left > 0)
    {
        size_t wanted = left < BUFFER_SIZE ? (size_t)left : BUFFER_SIZE;
        size_t size = fread(buffer, 1, wanted, file);
        bool has_machine_written = usb_drive_get_write_count() != write_count;
        if (size != wanted || has_machine_written || !send_all(request, buffer, size))
        {
            return false;
        }
        left -= (long)size;
    }

    return true;
}

static esp_err_t send_wrong_part(httpd_req_t* request)
{
    httpd_resp_set_status(request, "416 Range Not Satisfiable");
    return httpd_resp_send(request, NULL, 0);
}

static esp_err_t send_part(httpd_req_t* request, const char* path, const char* type)
{
    char full_path[FULL_PATH_SIZE];
    snprintf(full_path, sizeof(full_path), STORAGE_FOLDER "/%s", path);

    struct stat info;
    FILE* file = stat(full_path, &info) == 0 ? fopen(full_path, "rb") : NULL;
    if (file == NULL)
    {
        return web_page_change_send_result(request, SYNC_OWN_CHANGE_NOT_FOUND);
    }

    web_page_range_t range;
    if (!web_page_range_read(request, info.st_size, &range))
    {
        fclose(file);
        return send_wrong_part(request);
    }

    setvbuf(file, NULL, _IONBF, 0); // we have our own buffer
    char* buffer = malloc(BUFFER_SIZE);
    bool ok = buffer != NULL && send_head(request, type, &range, info.st_size) &&
              send_data(request, file, buffer, &range);

    free(buffer);
    fclose(file);
    return ok ? ESP_OK : ESP_FAIL; // ESP_FAIL closes the connection, so the browser sees an error
}

esp_err_t web_page_media_handle_get(httpd_req_t* request)
{
    if (!web_page_access_is_given(request) && !web_page_access_is_given_in_cookie(request))
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_NO_KEY, "Press the button on the stick first."
        );
    }

    char path[SYNC_OWN_CHANGE_PATH_SIZE];
    bool has_path =
        web_page_url_get_path(request, path, sizeof(path)) && storage_path_is_safe(path);
    const char* type = has_path ? get_type(path) : NULL;
    if (type == NULL)
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_BAD_REQUEST, "This is not a sound or video."
        );
    }

    web_page_drive_result_t result = web_page_drive_begin_read();
    if (result != WEB_PAGE_DRIVE_OK)
    {
        return web_page_drive_send_error(request, result);
    }

    esp_err_t sent = send_part(request, path, type);
    web_page_drive_end_read();
    return sent;
}
