#ifndef WEB_PAGE_CODE_H
#define WEB_PAGE_CODE_H

#include <stdbool.h>

// If the user opens the stick from the dashboard, the server gives the same code to the stick and to
// the browser. So the stick knows that this browser may see the files.

/**
 * @brief Check the code of a browser. After this, a right code doesn't work anymore.
 *
 * A code is also gone after a few wrong tries, so that nobody can guess it.
 *
 * @param[in] code The code from the browser
 *
 * @return true if it is right
 */
bool web_page_code_use(const char* code);

/**
 * @brief Compare two texts. This always takes the same time.
 *
 * If it stopped at the first wrong letter, someone could measure how much of a key is right.
 *
 * @param[in] a The first text
 * @param[in] b The second text
 *
 * @return true if they are the same
 */
bool web_page_code_is_same(const char* a, const char* b);

#endif // WEB_PAGE_CODE_H
