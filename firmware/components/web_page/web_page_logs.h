#ifndef WEB_PAGE_LOGS_H
#define WEB_PAGE_LOGS_H

#include <esp_http_server.h>

#include "logs.h"

/**
 * @brief Send the last lines of the log, one JSON object per line. Answers GET /api/logs.
 *
 * With ?after=12 it only sends the lines after line 12.
 */
esp_err_t web_page_logs_handle_get(httpd_req_t* request);

/**
 * @brief Write a line as JSON, like the page expects it.
 *
 * @return The text, or NULL if there is no memory. Free it with cJSON_free()
 */
char* web_page_logs_make_json(const logs_line_t* line);

/**
 * @brief Send everything that was written to the serial port. Answers GET /api/logs/all.
 */
esp_err_t web_page_logs_handle_get_all(httpd_req_t* request);

#endif // WEB_PAGE_LOGS_H
