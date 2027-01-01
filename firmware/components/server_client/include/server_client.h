#ifndef SERVER_CLIENT_H
#define SERVER_CLIENT_H

#include <stdbool.h>
#include <stddef.h>

// Sends HTTP and HTTPS requests to the NetStick server. Only one task may use this.

// Is returned instead of a status code if there was no complete answer.
#define SERVER_CLIENT_NO_ANSWER (-1)

// The kinds of data that the stick sends.
#define SERVER_CLIENT_TYPE_LINES "application/x-ndjson" // lines with JSON
#define SERVER_CLIENT_TYPE_FILE  "application/octet-stream"

// Status codes that the server uses.
#define SERVER_CLIENT_OK           200
#define SERVER_CLIENT_NO_CONTENT   204 // it worked, and there is nothing to send back
#define SERVER_CLIENT_PARTIAL      206 // the last part of a file
#define SERVER_CLIENT_NOT_CHANGED  304
#define SERVER_CLIENT_UNAUTHORIZED 401 // the server doesn't know this stick
#define SERVER_CLIENT_NOT_FOUND    404

/**
 * @brief A function that receives a part of the answer.
 *
 * @return false to stop the download
 */
typedef bool (*server_client_receive_t)(void* argument, const char* data, size_t size);

/**
 * @brief A function that sends the body of a request with server_client_write().
 *
 * It can be called a second time, if the connection was lost.
 *
 * @return false to stop
 */
typedef bool (*server_client_send_t)(void* argument);

/**
 * @brief A request to the server. Leave out what you don't need.
 */
typedef struct server_client_request_s
{
    const char* path; // for example "/api/device/manifest"

    // An extra header.
    const char* header_name;
    const char* header_value;

    // To send JSON. Without this and "send", it is a GET request.
    const char* json;

    // To send something that is too big to keep in memory.
    server_client_send_t send;
    size_t send_size;      // the exact number of bytes that it sends
    const char* send_type; // the kind of data, for example SERVER_CLIENT_TYPE_FILE

    // To receive the answer, if it has this status code.
    int expected_status;
    server_client_receive_t receive;

    void* argument; // is passed to "send" and "receive"

    // For a request where the server waits before it answers.
    int wait_seconds;          // how long the server can wait
    bool (*should_stop)(void); // is called while waiting. Returns true to stop the request.
} server_client_request_t;

/**
 * @brief Set the server for the next requests.
 *
 * @param[in] address For example "http://192.168.1.10:7842"
 * @param[in] token The token from pairing, or an empty text
 * @param[in] certificate The server's own certificate, which is then the only one that is accepted.
 *                        With an empty text, the certificate has to come from a known provider.
 */
void server_client_set_server(const char* address, const char* token, const char* certificate);

/**
 * @brief Accept any certificate, until the next server_client_set_server(). Also forgets the token.
 *
 * Somebody else can pretend to be the server then, so only use this to ask for the certificate.
 */
void server_client_accept_any_certificate(void);

/**
 * @brief Send a request and wait for the answer.
 *
 * @param[in] request The request
 *
 * @return The HTTP status code, or SERVER_CLIENT_NO_ANSWER
 */
int server_client_send(const server_client_request_t* request);

/**
 * @brief Send a part of the body. Only for the "send" function of a request.
 *
 * @param[in] data The bytes
 * @param[in] size Number of bytes
 *
 * @return false if the connection was lost
 */
bool server_client_write(const char* data, size_t size);

/**
 * @brief Get the ETag of the last answer. The server uses it as the version of the answer.
 *
 * @return The ETag, or an empty text
 */
const char* server_client_get_etag(void);

/**
 * @brief Get the address where the server sent the stick in the last answer.
 *
 * @return The address, or an empty text
 */
const char* server_client_get_location(void);

/**
 * @brief Get the reason why the last request failed.
 *
 * @return A message for the user
 */
const char* server_client_get_error(void);

/**
 * @brief Check if the last request failed because the server has a different file with this name.
 *
 * @return true if the stick can send the file again to replace it
 */
bool server_client_can_replace(void);

/**
 * @brief Close the connection.
 */
void server_client_close(void);

#endif // SERVER_CLIENT_H
