#ifndef WEB_PAGE_ACCESS_H
#define WEB_PAGE_ACCESS_H

#include <stdbool.h>

#include <esp_http_server.h>

// Not everyone on the network may see or change the files. After a press on the button, one browser
// gets a key. It saves the key, and sends it with every request. A browser that comes from the
// dashboard doesn't need the button, see web_page_code.h.

/**
 * @brief Check if the browser has the right key.
 *
 * @param[in] request The request
 *
 * @return true if it has access
 */
bool web_page_access_is_given(httpd_req_t* request);

/**
 * @brief Check if a text is the key of this stick.
 */
bool web_page_access_is_key(const char* text);

/**
 * @brief Check if the browser sent the right key in the cookie "key".
 *
 * Only use this for requests that don't change anything.
 *
 * @param[in] request The request
 *
 * @return true if it has access
 */
bool web_page_access_is_given_in_cookie(httpd_req_t* request);

/**
 * @brief Answer POST /api/access: send the key if the user just pressed the button, or if the
 * browser has the code from the dashboard.
 */
esp_err_t web_page_access_handle_post(httpd_req_t* request);

#endif // WEB_PAGE_ACCESS_H
