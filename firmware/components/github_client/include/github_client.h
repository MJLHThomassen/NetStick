#ifndef GITHUB_CLIENT_H
#define GITHUB_CLIENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Downloads files from the releases of NetStick on GitHub. This doesn't need a NetStick server.

// Is returned instead of a status code if there was no complete answer.
#define GITHUB_CLIENT_NO_ANSWER (-1)

#define GITHUB_CLIENT_OK      200
#define GITHUB_CLIENT_PARTIAL 206 // the last part of a file

/**
 * @brief A function that receives a part of the file.
 *
 * @return false to stop the download
 */
typedef bool (*github_client_receive_t)(void* argument, const char* data, size_t size);

/**
 * @brief A file to download.
 */
typedef struct github_client_request_s
{
    const char* path; // for example "latest/download/firmware.json"
    uint32_t start;   // skip this number of bytes

    github_client_receive_t receive;
    void* argument; // is passed to "receive"
} github_client_request_t;

/**
 * @brief Download a file. This waits until it is complete.
 *
 * @param[in] request The file
 *
 * @return GITHUB_CLIENT_OK, GITHUB_CLIENT_PARTIAL if "start" is not 0, or what went wrong: another
 *         HTTP status code or GITHUB_CLIENT_NO_ANSWER
 */
int github_client_download(const github_client_request_t* request);

#endif // GITHUB_CLIENT_H
