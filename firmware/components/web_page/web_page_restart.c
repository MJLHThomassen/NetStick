#include "web_page_restart.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "storage.h"

#define TASK_STACK_SIZE 2048
#define TASK_PRIORITY   5
#define DELAY_MS        1500 // time to send the answer

static void restart_task(void* argument)
{
    vTaskDelay(pdMS_TO_TICKS(DELAY_MS));
    storage_restart_when_safe();
}

void web_page_restart_soon(void)
{
    // Restart in another task, so that this one can send the answer.
    xTaskCreate(restart_task, "restart", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
}
