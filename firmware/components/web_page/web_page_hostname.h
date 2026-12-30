#ifndef WEB_PAGE_HOSTNAME_H
#define WEB_PAGE_HOSTNAME_H

#include <esp_http_server.h>

/**
 * @brief Answer POST /api/hostname: save another name for the stick, and restart.
 *
 * The JSON has "hostname". An empty text goes back to the first name.
 */
esp_err_t web_page_hostname_handle_post(httpd_req_t* request);

#endif // WEB_PAGE_HOSTNAME_H
