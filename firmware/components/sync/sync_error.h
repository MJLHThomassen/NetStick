#ifndef SYNC_ERROR_H
#define SYNC_ERROR_H

#define SYNC_ERROR_SIZE 160

/**
 * @brief The reason why something failed, as a message for the user.
 */
typedef struct sync_error_s
{
    char message[SYNC_ERROR_SIZE];
} sync_error_t;

/**
 * @brief Set the message.
 *
 * @param[out] error Gets the message
 * @param[in] format The message, like in printf()
 */
void sync_error_set(sync_error_t* error, const char* format, ...)
    __attribute__((format(printf, 2, 3)));

/**
 * @brief Set the message for a drive that can't be written.
 *
 * @param[out] error Gets the message
 */
void sync_error_set_write_failed(sync_error_t* error);

#endif // SYNC_ERROR_H
