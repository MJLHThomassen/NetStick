#include "status_light.h"

#include <stdint.h>

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "status_light_color.h"
#include "status_light_led.h"

#define TASK_STACK_SIZE 3072
#define TASK_PRIORITY   3
#define STEP_MS         50

static const char* TAG = "status_light";

static volatile bool s_is_button_held;

static void status_light_task(void* argument)
{
    status_light_color_t color = status_light_color_get(0, false);
    status_light_led_set(color);

    for (uint32_t time_ms = 0;; time_ms += STEP_MS)
    {
        status_light_color_t new_color = status_light_color_get(time_ms, s_is_button_held);

        if (!status_light_color_equals(new_color, color))
        {
            status_light_led_set(new_color);
            color = new_color;
        }

        vTaskDelay(pdMS_TO_TICKS(STEP_MS));
    }
}

void status_light_start(void)
{
    if (!status_light_led_start())
    {
        ESP_LOGW(TAG, "there is no status light");
        return;
    }

    xTaskCreate(status_light_task, "status_light", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);
}

void status_light_set_button_held(bool is_held)
{
    s_is_button_held = is_held;
}
