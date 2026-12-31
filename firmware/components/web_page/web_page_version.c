#include "web_page_version.h"

#include <esp_random.h>

#include "storage.h"
#include "usb_drive.h"

uint32_t web_page_version_get_files(void)
{
    return web_page_version_get_machine() + storage_get_change_count();
}

uint32_t web_page_version_get_machine(void)
{
    // Start with a random number, so that the number is also different after a restart.
    static uint32_t s_start;
    if (s_start == 0)
    {
        s_start = (esp_random() >> 1) | 1;
    }

    return s_start + usb_drive_get_write_count();
}
