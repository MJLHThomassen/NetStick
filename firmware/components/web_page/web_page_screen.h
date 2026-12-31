#ifndef WEB_PAGE_SCREEN_H
#define WEB_PAGE_SCREEN_H

#include <cJSON.h>
#include <esp_http_server.h>

/**
 * @brief Add the settings of the screen to the status, but only if the stick has a screen.
 *
 * "screen" has "turn" in degrees, "seconds" and "hidden". That is a list with the names of the
 * pages that the user doesn't want to see.
 *
 * @param[in,out] json The status
 */
void web_page_screen_add_status(cJSON* json);

/**
 * @brief Answer POST /api/screen: save the settings of the screen.
 *
 * The JSON has the same "turn", "seconds" and "hidden" as the status.
 */
esp_err_t web_page_screen_handle_post(httpd_req_t* request);

/**
 * @brief Answer GET /api/screen/picture?page=wifi&upright=1: send a picture of a page.
 *
 * "page" is a name as in "hidden". Without "upright=1" the picture is wide. The answer has all
 * pixels, row by row, with 2 bytes for every pixel.
 */
esp_err_t web_page_screen_handle_get_picture(httpd_req_t* request);

#endif // WEB_PAGE_SCREEN_H
