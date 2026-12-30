#ifndef SYNC_MANIFEST_H
#define SYNC_MANIFEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sync_error.h"
#include "sync_file.h"
#include "sync_list.h"

// The manifest is the list of files that should be on the stick. The server makes it. The first
// line has the header, and every other line has a file. See docs/sync-protocol.md.

/**
 * @brief The first line of the manifest.
 */
typedef struct sync_manifest_header_s
{
    char revision[SYNC_LIST_REVISION_SIZE];
    int file_count;
    int poll_seconds; // how often the stick should ask for changes
} sync_manifest_header_t;

/**
 * @brief A manifest that is saved on the drive. Free it with sync_manifest_free().
 */
typedef struct sync_manifest_s
{
    sync_manifest_header_t header;
    char etag[SYNC_LIST_ETAG_SIZE];
    uint64_t* path_hashes; // one for every file, sorted
} sync_manifest_t;

/**
 * @brief Read the header from the first line.
 *
 * @param[in] line The line
 * @param[out] header Gets the header
 *
 * @return false if this is not a manifest
 */
bool sync_manifest_parse_header(const char* line, sync_manifest_header_t* header);

/**
 * @brief Read a file from another line.
 *
 * @param[in] line The line
 * @param[out] file Gets the file
 *
 * @return false if the line is wrong
 */
bool sync_manifest_parse_file(const char* line, sync_file_t* file);

/**
 * @brief Download the manifest to the drive and check it.
 *
 * @param[out] manifest Gets the manifest. Free it if this returns true.
 * @param[out] error Gets the reason if it doesn't work
 *
 * @return true if the manifest is complete
 */
bool sync_manifest_download(sync_manifest_t* manifest, sync_error_t* error);

/**
 * @brief Check if a file is in the manifest.
 *
 * @param[in] manifest The manifest
 * @param[in] path_hash The hash of the path
 *
 * @return true if it is in the manifest
 */
bool sync_manifest_has_file(const sync_manifest_t* manifest, uint64_t path_hash);

/**
 * @brief Free the memory of a manifest.
 *
 * @param[in] manifest The manifest
 */
void sync_manifest_free(sync_manifest_t* manifest);

#endif // SYNC_MANIFEST_H
