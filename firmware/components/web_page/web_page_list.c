#include "web_page_list.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cJSON.h>

#include "storage_files.h"
#include "storage_list.h"
#include "sync_synced.h"
#include "usb_drive.h"
#include "web_page_drive.h"
#include "web_page_json.h"
#include "web_page_version.h"

#define BUFFER_SIZE   2048
#define END_LINE_SIZE 32

/**
 * @brief Everything that is needed to send the list.
 */
typedef struct list_writer_s
{
    httpd_req_t* request;
    sync_synced_t* synced;
    uint32_t write_count; // usb_drive_get_write_count() at the start
    int line_count;
    size_t length; // of the text in the buffer
    char buffer[BUFFER_SIZE];
} list_writer_t;

static bool flush_buffer(list_writer_t* writer)
{
    if (writer->length == 0)
    {
        return true; // sending nothing would end the answer
    }

    size_t length = writer->length;
    writer->length = 0;
    return httpd_resp_send_chunk(writer->request, writer->buffer, (ssize_t)length) == ESP_OK;
}

/**
 * @brief Add a line. Lines are collected in the buffer first, because that is faster.
 */
static bool add_line(list_writer_t* writer, const char* text)
{
    size_t length = strlen(text) + 1; // with the line break
    if (length > sizeof(writer->buffer) - writer->length && !flush_buffer(writer))
    {
        return false;
    }

    if (length > sizeof(writer->buffer))
    {
        return false;
    }

    memcpy(&writer->buffer[writer->length], text, length - 1);
    writer->buffer[writer->length + length - 1] = '\n';
    writer->length += length;
    return true;
}

static cJSON* make_entry_json(const list_writer_t* writer, const storage_list_entry_t* entry)
{
    cJSON* json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "path", entry->path);

    if (entry->is_folder)
    {
        cJSON_AddTrueToObject(json, "folder");
        return json;
    }

    uint32_t server_version = 0;
    bool is_from_server = sync_synced_has_file(writer->synced, entry->path, &server_version);

    // For a file from the server, server_version changes when the stick writes it.
    uint32_t drive_version =
        is_from_server ? web_page_version_get_machine() : web_page_version_get_files();

    cJSON_AddNumberToObject(json, "size", entry->size);
    cJSON_AddNumberToObject(json, "version", entry->changed ^ server_version ^ drive_version);
    cJSON_AddBoolToObject(json, "own", !is_from_server);

    int64_t changed = storage_list_get_time(entry->changed);
    if (changed != 0)
    {
        cJSON_AddNumberToObject(json, "changed", (double)changed);
    }

    return json;
}

/**
 * @brief Add a file or folder to the list.
 */
static bool handle_entry(void* argument, const storage_list_entry_t* entry)
{
    list_writer_t* writer = argument;

    if (usb_drive_get_write_count() != writer->write_count)
    {
        return false; // the machine wrote something, so what we read now can be wrong
    }

    cJSON* json = make_entry_json(writer, entry);
    char* text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (text == NULL)
    {
        return false;
    }

    writer->line_count++;
    bool ok = add_line(writer, text);
    cJSON_free(text);
    return ok;
}

/**
 * @brief Send the whole list.
 *
 * @return false if it stopped early. The browser sees that, because the last line is missing.
 */
static bool send_list(list_writer_t* writer)
{
    httpd_resp_set_type(writer->request, "application/x-ndjson");
    httpd_resp_set_hdr(writer->request, "Cache-Control", "no-store");

    if (!storage_list_run("", handle_entry, writer))
    {
        return false;
    }

    char end_line[END_LINE_SIZE];
    snprintf(end_line, sizeof(end_line), "{\"count\":%d}", writer->line_count);

    return add_line(writer, end_line) && flush_buffer(writer) &&
           httpd_resp_send_chunk(writer->request, NULL, 0) == ESP_OK;
}

esp_err_t web_page_list_handle_get(httpd_req_t* request)
{
    web_page_drive_result_t result = web_page_drive_begin_read();
    if (result != WEB_PAGE_DRIVE_OK)
    {
        return web_page_drive_send_error(request, result);
    }

    bool ok = false;
    list_writer_t* writer = calloc(1, sizeof(*writer));
    if (writer != NULL)
    {
        writer->request = request;
        writer->write_count = usb_drive_get_write_count();
        writer->synced = sync_synced_read();
        ok = writer->synced != NULL && send_list(writer);
        sync_synced_free(writer->synced);
    }
    free(writer);

    if (ok)
    {
        // The machine can have changed the files too, so measure the free space again.
        uint64_t total_bytes;
        uint64_t free_bytes;
        storage_files_get_space(&total_bytes, &free_bytes);
    }

    web_page_drive_end_read();
    return ok ? ESP_OK : ESP_FAIL; // ESP_FAIL closes the connection
}
