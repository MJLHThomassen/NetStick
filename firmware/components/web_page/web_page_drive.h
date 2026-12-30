#ifndef WEB_PAGE_DRIVE_H
#define WEB_PAGE_DRIVE_H

#include <stdbool.h>

#include <esp_http_server.h>

// Decides when the web page can use the drive.
//
// After a change, the stick keeps the drive for a few seconds. When the user makes more changes,
// the machine only has to read the drive again once.
//
// The web server uses one task for all requests. Only use these functions in that task.

typedef enum web_page_drive_result_e
{
    WEB_PAGE_DRIVE_OK,
    WEB_PAGE_DRIVE_USED_BY_MACHINE,
    WEB_PAGE_DRIVE_USED_BY_SYNC,
    WEB_PAGE_DRIVE_FAILED,
} web_page_drive_result_t;

/**
 * @brief Prepare the timer that gives the drive back.
 *
 * @param[in] server The web server
 */
void web_page_drive_start(httpd_handle_t server);

/**
 * @brief Open the drive to read files. The machine can still use it.
 *
 * @return WEB_PAGE_DRIVE_OK if it worked. Call web_page_drive_end_read() when you are done.
 */
web_page_drive_result_t web_page_drive_begin_read(void);

/**
 * @brief Stop reading files.
 */
void web_page_drive_end_read(void);

/**
 * @brief Take the drive to change files.
 *
 * @return WEB_PAGE_DRIVE_OK if it worked. Call web_page_drive_end_change() when you are done.
 */
web_page_drive_result_t web_page_drive_begin_change(void);

/**
 * @brief Stop changing files. The machine gets the drive back after a few seconds.
 *
 * @param[in] changed true if there are changes
 */
void web_page_drive_end_change(bool changed);

/**
 * @brief Give the drive back to the machine now, if the web page still has it.
 */
void web_page_drive_give_back(void);

/**
 * @brief Tell the browser why it can't use the drive now.
 *
 * @param[in] request The request to answer
 * @param[in] result The result of a function above
 *
 * @return ESP_OK if it was sent
 */
esp_err_t web_page_drive_send_error(httpd_req_t* request, web_page_drive_result_t result);

#endif // WEB_PAGE_DRIVE_H
