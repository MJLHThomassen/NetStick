#ifndef WEB_PAGE_LOGS_LIVE_H
#define WEB_PAGE_LOGS_LIVE_H

#include <esp_http_server.h>

// Sends new lines of the log to the open Logs tab right away, over a websocket.
//
// The page first sends {"key": "...", "after": 12}. Then the stick sends every line after number 12
// as one message, with the same JSON as GET /api/logs.

/**
 * @brief Handle a message from the page. The websocket is at /api/logs/live.
 */
esp_err_t web_page_logs_live_handle_message(httpd_req_t* request);

#endif // WEB_PAGE_LOGS_LIVE_H
