#ifndef WEB_PAGE_LOGS_H
#define WEB_PAGE_LOGS_H

#include <esp_http_server.h>

/**
 * @brief Send the last lines of the log, one JSON object per line. Answers GET /api/logs.
 *
 * With ?after=12 it only sends the lines after line 12.
 */
esp_err_t web_page_logs_handle_get(httpd_req_t* request);

/**
 * @brief Send everything that was written to the serial port. Answers GET /api/logs/all.
 */
esp_err_t web_page_logs_handle_get_all(httpd_req_t* request);

#endif // WEB_PAGE_LOGS_H
