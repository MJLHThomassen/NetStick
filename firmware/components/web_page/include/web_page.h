#ifndef WEB_PAGE_H
#define WEB_PAGE_H

#include <stdbool.h>

/**
 * @brief Start the web page of the stick, for its files and settings.
 */
void web_page_start(void);

/**
 * @brief Allow a paired stick to be paired again for the next 5 minutes.
 */
void web_page_allow_pairing(void);

/**
 * @brief Allow one more browser to see and change the files. It has to ask in the next minute.
 */
void web_page_allow_access(void);

/**
 * @brief Allow the browser that has this code. The code works once, for 60 seconds.
 *
 * The server makes the code when the user opens the stick from the dashboard.
 *
 * @param[in] code The code. A new code replaces the old one.
 *
 * @return false if the code has the wrong length
 */
bool web_page_allow_code(const char* code);

#endif // WEB_PAGE_H
