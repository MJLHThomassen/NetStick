#ifndef WEB_PAGE_VERSION_H
#define WEB_PAGE_VERSION_H

#include <stdint.h>

// Numbers that tell the browser that files can be different now. The date of a file is not enough
// for that. The stick has no clock, and some machines don't have one either.

/**
 * @brief Get a number that changes when the stick or the machine changed something on the drive.
 */
uint32_t web_page_version_get_files(void);

/**
 * @brief Get a number that changes when the machine wrote something to the drive.
 */
uint32_t web_page_version_get_machine(void);

#endif // WEB_PAGE_VERSION_H
