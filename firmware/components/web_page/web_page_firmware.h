#ifndef WEB_PAGE_FIRMWARE_H
#define WEB_PAGE_FIRMWARE_H

#include <cJSON.h>
#include <esp_http_server.h>

/**
 * @brief Add the update of the firmware to the status.
 *
 * "update" has "state", "version", "part" and "message". "part" is how much is downloaded, from 0 to
 * 1. "message" says why the last update failed.
 *
 * @param[in,out] json The status
 */
void web_page_firmware_add_status(cJSON* json);

/**
 * @brief Answer GET /api/firmware: send the new version and what is new in it.
 */
esp_err_t web_page_firmware_handle_get(httpd_req_t* request);

/**
 * @brief Answer POST /api/firmware/check: look for new firmware. The status shows if there is any.
 */
esp_err_t web_page_firmware_handle_check(httpd_req_t* request);

/**
 * @brief Answer POST /api/firmware/update: start the update. The JSON has the "version".
 */
esp_err_t web_page_firmware_handle_update(httpd_req_t* request);

#endif // WEB_PAGE_FIRMWARE_H
