#ifndef WEB_PAGE_RANGE_H
#define WEB_PAGE_RANGE_H

#include <stdbool.h>

#include <esp_http_server.h>

/**
 * @brief A part of a file. The first byte has number 0.
 */
typedef struct web_page_range_s
{
    long first;
    long size;
    bool is_whole_file; // the browser didn't ask for a part
} web_page_range_t;

/**
 * @brief Read which part of a file the browser wants, for example "Range: bytes=1000-1999".
 *
 * The part can be smaller than the browser asked. Then the browser asks for the rest later. In the
 * meantime the web server can answer other requests.
 *
 * @param[in] request The request
 * @param[in] file_size The size of the file in bytes
 * @param[out] range Gets the part to send
 *
 * @return false if the file doesn't have this part
 */
bool web_page_range_read(httpd_req_t* request, long file_size, web_page_range_t* range);

#endif // WEB_PAGE_RANGE_H
