#ifndef WEB_PAGE_JSON_H
#define WEB_PAGE_JSON_H

#include <cJSON.h>
#include <esp_http_server.h>

// Helpers to receive and send JSON.

#define WEB_PAGE_JSON_BAD_REQUEST "400 Bad Request"
#define WEB_PAGE_JSON_NO_KEY      "401 Unauthorized"
#define WEB_PAGE_JSON_FORBIDDEN   "403 Forbidden"
#define WEB_PAGE_JSON_NOT_FOUND   "404 Not Found"
#define WEB_PAGE_JSON_CONFLICT    "409 Conflict"
#define WEB_PAGE_JSON_LOCKED      "423 Locked"
#define WEB_PAGE_JSON_FAILED      "500 Internal Server Error"
#define WEB_PAGE_JSON_BUSY        "503 Service Unavailable"
#define WEB_PAGE_JSON_FULL        "507 Insufficient Storage"

/**
 * @brief Send JSON and free it.
 *
 * @param[in] request The request to answer
 * @param[in] json The JSON
 *
 * @return ESP_OK if it was sent
 */
esp_err_t web_page_json_send(httpd_req_t* request, cJSON* json);

/**
 * @brief Send an empty answer, to say that it worked.
 *
 * @param[in] request The request to answer
 *
 * @return ESP_OK if it was sent
 */
esp_err_t web_page_json_send_ok(httpd_req_t* request);

/**
 * @brief Send an error.
 *
 * @param[in] request The request to answer
 * @param[in] status For example WEB_PAGE_JSON_BAD_REQUEST
 * @param[in] message The message for the user
 *
 * @return ESP_OK if it was sent
 */
esp_err_t web_page_json_send_error(httpd_req_t* request, const char* status, const char* message);

/**
 * @brief Read the JSON from a request.
 *
 * @param[in] request The request
 *
 * @return The JSON. Free it with cJSON_Delete(). NULL if it is wrong, and then the error is
 *         already sent.
 */
cJSON* web_page_json_receive(httpd_req_t* request);

/**
 * @brief Get a text from JSON.
 *
 * @param[in] json The JSON
 * @param[in] key The name of the text
 *
 * @return The text, or an empty text if it doesn't exist
 */
const char* web_page_json_get_text(const cJSON* json, const char* key);

#endif // WEB_PAGE_JSON_H
