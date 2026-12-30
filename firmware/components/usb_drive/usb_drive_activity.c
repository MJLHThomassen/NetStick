#include "usb_drive_activity.h"

#include <esp_timer.h>

#include "usb_drive.h"

#define US_PER_MS 1000

// These are used by more than one task. "volatile" makes sure that they are read again every time.
static volatile bool s_ejected;
static volatile int64_t s_last_use_us;
static volatile int64_t s_last_write_us;
static volatile uint32_t s_write_count;

static int64_t get_ms_since(int64_t time_us)
{
    return (esp_timer_get_time() - time_us) / US_PER_MS;
}

void usb_drive_activity_add_read(void)
{
    s_last_use_us = esp_timer_get_time();
}

void usb_drive_activity_start_write(void)
{
    s_last_write_us = esp_timer_get_time();
    s_write_count++;
}

void usb_drive_activity_end_write(void)
{
    s_last_use_us = esp_timer_get_time();
    s_last_write_us = s_last_use_us;
}

void usb_drive_activity_set_ejected(bool ejected)
{
    s_ejected = ejected;
}

bool usb_drive_activity_is_ejected(void)
{
    return s_ejected;
}

void usb_drive_insert(void)
{
    s_ejected = false;
    s_last_use_us = esp_timer_get_time();
}

int64_t usb_drive_get_idle_ms(void)
{
    if (!usb_drive_is_connected() || s_ejected)
    {
        return INT64_MAX;
    }

    return get_ms_since(s_last_use_us);
}

int64_t usb_drive_get_ms_since_write(void)
{
    if (s_write_count == 0)
    {
        return INT64_MAX;
    }

    return get_ms_since(s_last_write_us);
}

uint32_t usb_drive_get_write_count(void)
{
    return s_write_count;
}
