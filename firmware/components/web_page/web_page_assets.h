#ifndef WEB_PAGE_ASSETS_H
#define WEB_PAGE_ASSETS_H

#include <esp_http_server.h>

/**
 * @brief Send a file of the web page itself, like /style.css. They are in the folder page/.
 *
 * @return ESP_ERR_NOT_FOUND if there is no such file. Then no answer is sent yet.
 */
esp_err_t web_page_assets_handle_get(httpd_req_t* request);

#endif // WEB_PAGE_ASSETS_H
