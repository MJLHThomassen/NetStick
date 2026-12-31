// Every line of the list has a file, and the last line has the number of files:
//   {"path":"Flowers/old rose.pes","size":48211}
//   {"files":1,"more":0}
#include "sync_own_files_writer.h"

#include <stdio.h>
#include <string.h>

#include <cJSON.h>

#include "server_client.h"
#include "storage_list.h"
#include "sync_path.h"
#include "usb_drive.h"

// The limits of the server.
#define MAX_FILES (2000)
#define MAX_SIZE  (1000 * 1000)

#define END_LINE_SIZE 64
#define HASH_FACTOR   0x100000001b3

static bool has_machine_written(const sync_own_files_writer_t* writer)
{
    return usb_drive_get_write_count() != writer->write_count;
}

/**
 * @brief Send the text that is in the buffer.
 */
static bool flush_buffer(sync_own_files_writer_t* writer)
{
    bool ok =
        writer->buffer_length == 0 || server_client_write(writer->buffer, writer->buffer_length);
    writer->buffer_length = 0;
    return ok;
}

/**
 * @brief Send a text. Short texts are collected in the buffer first, because that is faster.
 */
static bool send_text(sync_own_files_writer_t* writer, const char* text, size_t length)
{
    size_t room = sizeof(writer->buffer) - writer->buffer_length;
    if (length > room && !flush_buffer(writer))
    {
        return false;
    }

    if (length > sizeof(writer->buffer))
    {
        return server_client_write(text, length);
    }

    memcpy(&writer->buffer[writer->buffer_length], text, length);
    writer->buffer_length += length;
    return true;
}

/**
 * @brief Add a text to the list.
 */
static bool add_text(sync_own_files_writer_t* writer, const char* text)
{
    size_t length = strlen(text);
    writer->size += length;
    writer->hash = (writer->hash ^ sync_path_hash(text)) * HASH_FACTOR;

    return !writer->is_sending || send_text(writer, text, length);
}

/**
 * @brief Add the line of a file, if it still fits.
 */
static bool add_file_line(sync_own_files_writer_t* writer, const char* path, uint32_t size)
{
    cJSON* json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "path", path);
    cJSON_AddNumberToObject(json, "size", size);
    char* text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (text == NULL)
    {
        return false;
    }

    bool ok = true;
    if (writer->size + strlen(text) + 1 > MAX_SIZE)
    {
        writer->left_out_count++;
    }
    else
    {
        writer->file_count++;
        ok = add_text(writer, text) && add_text(writer, "\n");
    }

    cJSON_free(text);
    return ok;
}

/**
 * @brief Add a file to the list, unless the stick put it on the drive.
 */
static bool handle_entry(void* argument, const storage_list_entry_t* entry)
{
    sync_own_files_writer_t* writer = argument;

    if (has_machine_written(writer))
    {
        return false; // what we read now can be wrong
    }

    if (entry->is_folder ||
        sync_list_find(&writer->synced, sync_path_hash_any_case(entry->path)) != NULL)
    {
        return true;
    }

    // When one file is left out, all files after it are left out too.
    if (writer->left_out_count > 0 || writer->file_count == MAX_FILES)
    {
        writer->left_out_count++;
        return true;
    }

    return add_file_line(writer, entry->path, entry->size);
}

/**
 * @brief Make the whole list.
 */
static bool write_list(sync_own_files_writer_t* writer)
{
    writer->file_count = 0;
    writer->left_out_count = 0;
    writer->size = 0;
    writer->hash = 0;
    writer->buffer_length = 0;

    if (!storage_list_run("", handle_entry, writer))
    {
        return false;
    }

    char end_line[END_LINE_SIZE];
    snprintf(
        end_line,
        sizeof(end_line),
        "{\"files\":%d,\"more\":%d}\n",
        writer->file_count,
        writer->left_out_count
    );

    return add_text(writer, end_line) && !has_machine_written(writer) && flush_buffer(writer);
}

bool sync_own_files_writer_measure(sync_own_files_writer_t* writer)
{
    writer->is_sending = false;
    return write_list(writer);
}

bool sync_own_files_writer_send(void* argument)
{
    sync_own_files_writer_t* writer = argument;
    writer->is_sending = true;
    return write_list(writer);
}
