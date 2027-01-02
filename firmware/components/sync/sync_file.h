#ifndef SYNC_FILE_H
#define SYNC_FILE_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "sync_path.h"

// Room for a line in one of the stick's own files.
#define SYNC_FILE_LINE_SIZE 528 // a line can have two long paths, see sync_move.h

// A SHA-256 is a checksum of the data in a file. It is written with 64 letters and digits.
#define SYNC_FILE_SHA_LENGTH 64

/**
 * @brief A file as the server describes it.
 */
typedef struct sync_file_s
{
    char path[SYNC_PATH_SIZE];
    char sha[SYNC_FILE_SHA_LENGTH + 1];
    uint32_t size;
    int64_t changed; // when it changed on the server, in seconds since 1970. 0 if not known.
} sync_file_t;

/**
 * @brief Open a file with a bigger buffer than normal, which is faster.
 *
 * @param[in] full_path The full path
 * @param[in] mode The same as in fopen()
 *
 * @return The file, or NULL if it doesn't work
 */
FILE* sync_file_open(const char* full_path, const char* mode);

/**
 * @brief Close a file, and make sure that everything is on the drive.
 *
 * @param[in] file The file
 *
 * @return true if everything was written
 */
bool sync_file_close(FILE* file);

/**
 * @brief Read a line without the line break.
 *
 * @param[in] file The file
 * @param[out] line Gets the line. Has room for SYNC_FILE_LINE_SIZE bytes.
 *
 * @return false at the end of the file, or if the line is not complete
 */
bool sync_file_read_line(FILE* file, char* line);

/**
 * @brief Calculate the SHA-256 of a file on the drive.
 *
 * @param[in] full_path The full path
 * @param[out] sha Gets the SHA-256. Has room for SYNC_FILE_SHA_LENGTH + 1 bytes.
 *
 * @return true if it worked
 */
bool sync_file_get_sha(const char* full_path, char* sha);

/**
 * @brief Check if a file on the drive has the right data.
 *
 * @param[in] full_path The full path
 * @param[in] expected The size and SHA-256 that it should have
 *
 * @return true if the file exists and has the right data
 */
bool sync_file_matches(const char* full_path, const sync_file_t* expected);

#endif // SYNC_FILE_H
