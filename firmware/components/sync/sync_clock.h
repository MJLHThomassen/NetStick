#ifndef SYNC_CLOCK_H
#define SYNC_CLOCK_H

// Sets the clock of a stick without a server. With a server, server_client does this.

/**
 * @brief Get the time from the internet, now and every hour. Call this when the stick is online.
 */
void sync_clock_start(void);

/**
 * @brief Stop getting the time from the internet.
 */
void sync_clock_stop(void);

#endif // SYNC_CLOCK_H
