#ifndef WEB_PAGE_LIST_H
#define WEB_PAGE_LIST_H

#include <esp_http_server.h>

/**
 * @brief Answer GET /api/files: a list of all files and folders on the drive.
 *
 * Every line has a file or folder, and the last line has the number of lines before it:
 *   {"path":"Flowers","folder":true}
 *   {"path":"Flowers/Tulip.pes","size":48211,"version":123456,"own":true}
 *   {"count":2}
 *
 * "own" is false for a file from the server. "version" changes when the file changes.
 */
esp_err_t web_page_list_handle_get(httpd_req_t* request);

#endif // WEB_PAGE_LIST_H
