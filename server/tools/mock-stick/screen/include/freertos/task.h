#pragma once

#define vTaskDelay(TICKS) ((void)(TICKS))
#define vTaskDelete(TASK) ((void)(TASK))
#define xTaskCreate(FUNCTION, NAME, SIZE, ARGUMENT, PRIORITY, HANDLE) ((void)(FUNCTION))
