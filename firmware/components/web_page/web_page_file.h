#ifndef WEB_PAGE_FILE_H
#define WEB_PAGE_FILE_H

#include <esp_http_server.h>

// The address of these requests has the path of the file: /api/file?path=Flowers%2FTulip.pes

/**
 * @brief Answer GET /api/file: send a file to the browser.
 */
esp_err_t web_page_file_handle_get(httpd_req_t* request);

/**
 * @brief Answer PUT /api/file: save a file from the browser. Never overwrites a file.
 */
esp_err_t web_page_file_handle_put(httpd_req_t* request);

#endif // WEB_PAGE_FILE_H
