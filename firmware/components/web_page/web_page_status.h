#ifndef WEB_PAGE_STATUS_H
#define WEB_PAGE_STATUS_H

#include <esp_http_server.h>

/**
 * @brief Answer GET /api/status: everything that the web page shows, except the files.
 */
esp_err_t web_page_status_handle_get(httpd_req_t* request);

#endif // WEB_PAGE_STATUS_H
