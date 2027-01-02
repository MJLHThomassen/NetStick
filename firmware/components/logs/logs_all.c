#include "logs_all.h"

#include <stdint.h>

#include <freertos/FreeRTOS.h>

#include "logs.h"

#define MEMORY_SIZE (16 * 1024)

// The end of the memory continues at its start, so new text replaces the oldest text.
static char s_memory[MEMORY_SIZE];
static uint32_t s_written_count; // all bytes since the start, also the ones that are replaced
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;

void logs_all_add(const char* text)
{
    portENTER_CRITICAL(&s_lock);
    for (; *text != '\0'; text++)
    {
        s_memory[s_written_count % MEMORY_SIZE] = *text;
        s_written_count++;
    }
    portEXIT_CRITICAL(&s_lock);
}

size_t logs_all_read(uint32_t* position, char* buffer, size_t size)
{
    size_t length = 0;

    portENTER_CRITICAL(&s_lock);
    if (s_written_count > MEMORY_SIZE && *position < s_written_count - MEMORY_SIZE)
    {
        *position = s_written_count - MEMORY_SIZE;
    }
    while (length < size && *position < s_written_count)
    {
        buffer[length] = s_memory[*position % MEMORY_SIZE];
        length++;
        (*position)++;
    }
    portEXIT_CRITICAL(&s_lock);

    return length;
}
