#ifndef SYNC_FIND_SERVER_H
#define SYNC_FIND_SERVER_H

#include <stdbool.h>

#include "settings.h"

// Finds out how to reach the server that the user entered. The stick uses exactly that address. If
// it has no "http://" or "https://", the stick tries HTTPS first.
//
// A certificate proves which server the stick talks to, and HTTPS uses it to encrypt everything.
// A server on the internet has one from a provider that the stick knows. Other NetStick servers make
// their own. The stick then only accepts that one. sync_pair_proof.h checks that it is the right one.

/**
 * @brief How to reach a server.
 */
typedef struct sync_found_server_s
{
    char address[SETTINGS_SERVER_SIZE];          // with "http://" or "https://"
    char certificate[SETTINGS_CERTIFICATE_SIZE]; // the server's own, or an empty text
    bool has_wrong_certificate; // the server answered, but its certificate is not valid
} sync_found_server_t;

/**
 * @brief Find a server.
 *
 * @param[in] entered The address that the user entered, with or without "http://" or "https://"
 * @param[out] server Gets the server
 *
 * @return false if there is no server that the stick can use
 */
bool sync_find_server(const char* entered, sync_found_server_t* server);

#endif // SYNC_FIND_SERVER_H
