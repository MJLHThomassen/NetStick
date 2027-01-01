#ifndef SERVER_CLIENT_CONNECTION_H
#define SERVER_CLIENT_CONNECTION_H

#include <stdbool.h>
#include <stddef.h>

#include "server_client.h"

// The connection itself. server_client.c uses it to send requests.

/**
 * @brief Set the server. Closes the old connection.
 */
void server_client_connection_set_server(
    const char* address, const char* token, const char* certificate
);

/**
 * @brief Accept any certificate, until the next server is set. Also forgets the token.
 */
void server_client_connection_accept_any_certificate(void);

/**
 * @brief Send a request and read the headers of the answer. Connects first if that is needed.
 *
 * @return true if the server answered
 */
bool server_client_connection_send(const server_client_request_t* request);

/**
 * @brief Read a part of the answer.
 *
 * @param[out] data Gets the bytes
 * @param[in] size Room in data
 *
 * @return The number of bytes, 0 at the end, or less than 0 if it failed
 */
int server_client_connection_read(char* data, size_t size);

/**
 * @brief Get the status code of the answer.
 *
 * @return The HTTP status code
 */
int server_client_connection_get_status(void);

/**
 * @brief Check if the whole answer was received.
 *
 * @return true if it is complete
 */
bool server_client_connection_is_complete(void);

/**
 * @brief Close the connection.
 */
void server_client_connection_close(void);

#endif // SERVER_CLIENT_CONNECTION_H
