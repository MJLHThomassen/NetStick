#ifndef LOGS_ALL_H
#define LOGS_ALL_H

// Everything that was written to the serial port since the start. logs_all_read() is in logs.h.

/**
 * @brief Add a text. It replaces the oldest text if the memory is full.
 */
void logs_all_add(const char* text);

#endif // LOGS_ALL_H
