#include "sync_conflicts.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "sync.h"
#include "sync_path.h"

#define MAX_CONFLICTS 20

static char s_paths[MAX_CONFLICTS][SYNC_PATH_SIZE];
static int s_count;

// Makes sure that nobody reads the list while it changes.
static SemaphoreHandle_t s_lock;

void sync_conflicts_start(void)
{
    s_lock = xSemaphoreCreateMutex();
}

void sync_conflicts_clear(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_count = 0;
    xSemaphoreGive(s_lock);
}

void sync_conflicts_add(const char* path)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);

    if (s_count < MAX_CONFLICTS)
    {
        strlcpy(s_paths[s_count], path, SYNC_PATH_SIZE);
        s_count++;
    }

    xSemaphoreGive(s_lock);
}

bool sync_get_conflict(int index, char* path, size_t size)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);

    bool exists = index < s_count;
    if (exists)
    {
        strlcpy(path, s_paths[index], size);
    }

    xSemaphoreGive(s_lock);
    return exists;
}
