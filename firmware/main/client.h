#pragma once
#include <stdbool.h>
#include <stddef.h>

/**
 * Receives a part of the answer.
 * @return false to stop the download
 */
typedef bool (*client_receive_t)(void *arg, const char *data, size_t size);

typedef struct {
    const char *path;        // For example "/api/device/manifest"
    const char *body;        // JSON to send with POST, or NULL
    bool (*send)(void *arg); // Sends JSON lines with POST, by calling client_write(). NULL if there are none
    size_t send_size;        // How many bytes it sends
    const char *header;      // Name of an extra header, or NULL
    const char *header_value;
    int want;                // Status code for which receive is called
    client_receive_t receive;
    void *arg;
} client_request_t;

/** Set the server address and token for the next requests. The token can be empty. */
void client_use(const char *server, const char *token);

/**
 * Send a request to the server.
 * @return The HTTP status code, or -1 if there was no complete answer
 */
int client_send(const client_request_t *request);

/**
 * Send a part of the request. Only for the send function of a request.
 * @return false if the connection was lost
 */
bool client_write(const char *data, size_t size);

/** @return The ETag of the last answer, or an empty string */
const char *client_etag(void);

/** @return Message for the user about the last request that failed */
const char *client_error(void);

/** Close the connection. */
void client_close(void);
