#ifndef WEB_PAGE_URL_H
#define WEB_PAGE_URL_H

#include <stdbool.h>
#include <stddef.h>

#include <esp_http_server.h>

/**
 * @brief Get the path of a file from an address like /api/file?path=Flowers%2FTulip.pes
 *
 * @param[in] request The request
 * @param[out] path Gets the path, like "Flowers/Tulip.pes"
 * @param[in] size Size of path
 *
 * @return false if there is no path, or if it is too long
 */
bool web_page_url_get_path(httpd_req_t* request, char* path, size_t size);

#endif // WEB_PAGE_URL_H
