#ifndef LOGS_H
#define LOGS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Keeps the last lines of the log, for the Logs tab of the web page.
//
// The lines are in RTC memory, a small piece of memory that keeps its contents when the chip
// restarts or crashes. They are gone when the stick is unplugged. Nothing is saved in the flash.
//
// For the download there is also everything that was written to the serial port since the start, in
// normal memory. That is gone after a restart. Lines of the web server are left out, because they
// can have a key in them.

#define LOGS_LINE_COUNT 20
#define LOGS_PART_SIZE  16
#define LOGS_TEXT_SIZE  201

typedef enum logs_level_e
{
    LOGS_LEVEL_INFO,
    LOGS_LEVEL_WARNING,
    LOGS_LEVEL_ERROR,
} logs_level_t;

typedef struct logs_line_s
{
    uint32_t id;    // 1 for the first line. Newer lines have a higher number
    uint32_t time;  // seconds since 1970, or since the start if the stick had no clock yet
    bool has_clock; // false if time is since the start
    bool is_before; // true if the line is from before the last restart
    logs_level_t level;
    char part[LOGS_PART_SIZE]; // which part of the firmware wrote it, like "sync"
    char text[LOGS_TEXT_SIZE];
} logs_line_t;

/**
 * @brief Start to keep the log, and write why the stick started. Call this first.
 */
void logs_start(void);

/**
 * @brief Get the number of the newest line.
 *
 * @return The number, or 0 if there are no lines
 */
uint32_t logs_get_newest_id(void);

/**
 * @brief Get the first line after another one.
 *
 * @param[in] id The number of the other line, or 0 to get the oldest line
 * @param[out] line Gets the line
 *
 * @return false if there are no newer lines
 */
bool logs_get_next(uint32_t id, logs_line_t* line);

/**
 * @brief Read the next part of everything that was written to the serial port.
 *
 * @param[in,out] position Where to read. Start with 0. This function moves it to the next part
 * @param[out] buffer Gets the text, without a '\0' at the end
 * @param[in] size The size of the buffer
 *
 * @return How many bytes were read, or 0 at the end
 */
size_t logs_all_read(uint32_t* position, char* buffer, size_t size);

#endif // LOGS_H
