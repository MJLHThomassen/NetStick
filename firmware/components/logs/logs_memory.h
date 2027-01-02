#ifndef LOGS_MEMORY_H
#define LOGS_MEMORY_H

#include "logs.h"

// The lines in RTC memory. logs_get_newest_id() and logs_get_next() are in logs_memory.c too.

/**
 * @brief Keep the lines from before the restart, or start with an empty log if there are none.
 */
void logs_memory_start(void);

/**
 * @brief Add a line. It replaces the oldest one if the memory is full.
 *
 * A line that is the same as the newest one is left out.
 *
 * @param[in] level How bad it is
 * @param[in] part Which part of the firmware wrote it
 * @param[in] text The text. It is cut off if it is too long
 */
void logs_memory_add(logs_level_t level, const char* part, const char* text);

#endif // LOGS_MEMORY_H
