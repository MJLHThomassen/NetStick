#ifndef WEB_PAGE_PAIRING_H
#define WEB_PAGE_PAIRING_H

#include <stdbool.h>

#include <cJSON.h>
#include <esp_http_server.h>

/**
 * @brief Check if the user may pair the stick now.
 *
 * Someone else on the network must not be able to take over a paired stick. So the user has to
 * press the button first.
 *
 * @return true if it is allowed
 */
bool web_page_pairing_is_allowed(void);

/**
 * @brief Save the server address and the pairing code for the next sync.
 *
 * @param[in] json The JSON from the web page, with "server" and "code"
 *
 * @return NULL if it worked, or a message for the user
 */
const char* web_page_pairing_save(const cJSON* json);

/**
 * @brief Answer POST /api/pair.
 */
esp_err_t web_page_pairing_handle_post(httpd_req_t* request);

#endif // WEB_PAGE_PAIRING_H
