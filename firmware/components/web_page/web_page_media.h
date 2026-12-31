#ifndef WEB_PAGE_MEDIA_H
#define WEB_PAGE_MEDIA_H

#include <esp_http_server.h>

// Sound and video for the previews. The browser asks for one part of a file at a time, so it can
// start to play right away, and skip to another moment.

/**
 * @brief Answer GET /api/media?path=Songs%2FRose.mp3: send a part of a sound or video.
 *
 * The browser can't send its key in a header here, because the player makes the request. So this
 * address also accepts the key in a cookie.
 */
esp_err_t web_page_media_handle_get(httpd_req_t* request);

#endif // WEB_PAGE_MEDIA_H
