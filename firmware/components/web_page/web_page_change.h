#ifndef WEB_PAGE_CHANGE_H
#define WEB_PAGE_CHANGE_H

#include <esp_http_server.h>

#include "sync_own_change.h"

// The requests that change the drive. Uploads are in web_page_file.h.

/**
 * @brief Answer POST /api/folder: make a folder. The JSON has "path".
 */
esp_err_t web_page_change_handle_folder(httpd_req_t* request);

/**
 * @brief Answer POST /api/move: move or rename a file or folder. The JSON has "from" and "to".
 */
esp_err_t web_page_change_handle_move(httpd_req_t* request);

/**
 * @brief Answer POST /api/delete: delete a file or folder. The JSON has "path".
 */
esp_err_t web_page_change_handle_delete(httpd_req_t* request);

/**
 * @brief Answer POST /api/take: take the drive for a few seconds.
 *
 * The browser does this before an upload. Otherwise it sends the whole file before it hears that
 * the machine is using the drive.
 */
esp_err_t web_page_change_handle_take(httpd_req_t* request);

/**
 * @brief Answer POST /api/reconnect: let the machine read the drive again.
 */
esp_err_t web_page_change_handle_reconnect(httpd_req_t* request);

/**
 * @brief Answer POST /api/sync: ask the server for changes now.
 */
esp_err_t web_page_change_handle_sync(httpd_req_t* request);

/**
 * @brief Send the result of a change to the browser.
 *
 * @param[in] request The request to answer
 * @param[in] result The result
 *
 * @return ESP_OK if it was sent
 */
esp_err_t web_page_change_send_result(httpd_req_t* request, sync_own_change_result_t result);

#endif // WEB_PAGE_CHANGE_H
