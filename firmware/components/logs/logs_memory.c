#include "logs_memory.h"

#include <string.h>
#include <time.h>

#include <esp_attr.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>

#define MAGIC         0x4e534c31 // shows that the memory has our lines. Change it with logs_line_t
#define US_PER_SECOND 1000000
#define YEAR_2025     1735689600 // an earlier time means that the clock is not set

// After the stick is plugged in, this memory has random contents. After a restart it still has the
// lines from before.
typedef struct memory_s
{
    uint32_t magic;
    uint32_t newest_id;
    logs_line_t lines[LOGS_LINE_COUNT]; // line 21 replaces line 1, and so on
} memory_t;

static RTC_NOINIT_ATTR memory_t s_memory;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;

static logs_line_t* get_place(uint32_t id)
{
    return &s_memory.lines[id % LOGS_LINE_COUNT];
}

/**
 * @brief Check if a line is there, and not damaged by a crash.
 */
static bool is_line_ok(uint32_t id)
{
    const logs_line_t* line = get_place(id);
    return id != 0 && line->id == id && line->level <= LOGS_LEVEL_ERROR &&
           memchr(line->part, '\0', sizeof(line->part)) != NULL &&
           memchr(line->text, '\0', sizeof(line->text)) != NULL;
}

/**
 * @brief Copy a text, and cut it off if it is too long. This doesn't cut through a letter like "é".
 */
static void copy_text(char* output, const char* input, size_t size)
{
    size_t length = strlen(input);
    if (length >= size)
    {
        length = size - 1;
        while (length > 0 && ((unsigned char)input[length] & 0xc0) == 0x80)
        {
            length--;
        }
    }

    memcpy(output, input, length);
    output[length] = '\0';
}

void logs_memory_start(void)
{
    if (s_memory.magic != MAGIC || !is_line_ok(s_memory.newest_id))
    {
        memset(&s_memory, 0, sizeof(s_memory));
        s_memory.magic = MAGIC;
        return;
    }

    for (size_t i = 0; i < LOGS_LINE_COUNT; i++)
    {
        s_memory.lines[i].is_before = true;
    }
}

/**
 * @brief Check if a line says the same as the newest one, like "disconnected" at every new try.
 */
static bool is_repeated(const logs_line_t* line)
{
    const logs_line_t* newest = get_place(s_memory.newest_id);
    return is_line_ok(s_memory.newest_id) && !newest->is_before && newest->level == line->level &&
           strcmp(newest->part, line->part) == 0 && strcmp(newest->text, line->text) == 0;
}

void logs_memory_add(logs_level_t level, const char* part, const char* text)
{
    static logs_line_t s_line; // logs.c adds one line at a time

    time_t now = time(NULL);
    s_line.has_clock = now >= YEAR_2025;
    s_line.time = (uint32_t)(s_line.has_clock ? now : esp_timer_get_time() / US_PER_SECOND);
    s_line.level = level;
    copy_text(s_line.part, part, sizeof(s_line.part));
    copy_text(s_line.text, text, sizeof(s_line.text));
    if (is_repeated(&s_line))
    {
        return;
    }

    portENTER_CRITICAL(&s_lock);
    s_line.id = s_memory.newest_id + 1;
    *get_place(s_line.id) = s_line;
    s_memory.newest_id = s_line.id;
    portEXIT_CRITICAL(&s_lock);
}

uint32_t logs_get_newest_id(void)
{
    return s_memory.newest_id;
}

bool logs_get_next(uint32_t id, logs_line_t* line)
{
    bool is_found = false;

    portENTER_CRITICAL(&s_lock);
    uint32_t newest = s_memory.newest_id;
    uint32_t next = id + 1;
    if (newest >= LOGS_LINE_COUNT && next <= newest - LOGS_LINE_COUNT)
    {
        next = newest - LOGS_LINE_COUNT + 1; // the lines before this one are gone
    }

    for (; next <= newest && !is_found; next++)
    {
        is_found = is_line_ok(next);
        if (is_found)
        {
            *line = *get_place(next);
        }
    }
    portEXIT_CRITICAL(&s_lock);

    return is_found;
}
