#ifndef WEB_PAGE_ALONE_H
#define WEB_PAGE_ALONE_H

#include <cJSON.h>
#include <esp_http_server.h>

// For a stick without a server. Then the user chooses the name on the web page.

/**
 * @brief Save the name from the browser.
 *
 * @param[in] json Has the new name in "name". An empty name removes it.
 *
 * @return NULL if it worked, or a message for the user
 */
const char* web_page_alone_save_name(const cJSON* json);

/**
 * @brief Answer POST /api/name.
 */
esp_err_t web_page_alone_handle_name(httpd_req_t* request);

/**
 * @brief Answer POST /api/disconnect. The stick disconnects from its server.
 */
esp_err_t web_page_alone_handle_disconnect(httpd_req_t* request);

#endif // WEB_PAGE_ALONE_H
