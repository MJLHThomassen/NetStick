#ifndef WEB_PAGE_SEND_H
#define WEB_PAGE_SEND_H

#include <cJSON.h>
#include <esp_http_server.h>

/**
 * @brief Add the file that the stick is putting on the server to the status.
 *
 * "send" has "state", "path", "message", "exists", "sent" and "total". The last two are in bytes. If
 * it failed, "message" is for the user. "exists" is true if the server already has a different file
 * with this name.
 *
 * @param[in,out] json The status
 */
void web_page_send_add_status(cJSON* json);

/**
 * @brief Answer POST /api/send: put one of the user's own files on the server. The JSON has "path",
 * and "replace" to replace a different file with the same name.
 *
 * The stick sends the file in the background. The status tells how it goes.
 */
esp_err_t web_page_send_handle_post(httpd_req_t* request);

#endif // WEB_PAGE_SEND_H
