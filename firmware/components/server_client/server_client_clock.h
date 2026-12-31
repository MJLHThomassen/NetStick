#ifndef SERVER_CLIENT_CLOCK_H
#define SERVER_CLIENT_CLOCK_H

/**
 * @brief Set the clock of the stick to the time of the server.
 *
 * The stick has no clock that keeps running without power. With the right time, new files on the
 * drive get the right date.
 *
 * @param[in] date The Date header of an answer, like "Thu, 31 Dec 2026 09:00:00 GMT"
 */
void server_client_clock_set(const char* date);

#endif // SERVER_CLIENT_CLOCK_H
