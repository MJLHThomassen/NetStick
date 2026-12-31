#include "web_page_range.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#define HEADER_SIZE   64
#define UNIT          "bytes="
#define MAX_PART_SIZE (512L * 1024)

/**
 * @brief Read a number, and move the text to what comes after it.
 *
 * @return false if there is no number, or if it is too large
 */
static bool read_number(const char** text, long* number)
{
    if (!isdigit((unsigned char)**text))
    {
        return false;
    }

    char* end;
    errno = 0;
    *number = strtol(*text, &end, 10);
    *text = end;
    return errno == 0;
}

/**
 * @brief Read "first-last", "first-" or "-size". The last one means the end of the file.
 *
 * @return false if the text is something else
 */
static bool read_part(const char* text, long file_size, long* first, long* last)
{
    *last = file_size - 1;

    if (*text == '-')
    {
        text++;
        long size;
        if (!read_number(&text, &size) || size == 0)
        {
            return false;
        }
        *first = size < file_size ? file_size - size : 0;
        return *text == '\0';
    }

    if (!read_number(&text, first) || *text != '-')
    {
        return false;
    }

    text++;
    if (*text == '\0')
    {
        return true;
    }

    long wanted_last;
    if (!read_number(&text, &wanted_last) || *text != '\0')
    {
        return false;
    }
    if (wanted_last < *last)
    {
        *last = wanted_last;
    }
    return true;
}

bool web_page_range_read(httpd_req_t* request, long file_size, web_page_range_t* range)
{
    char header[HEADER_SIZE];
    esp_err_t result = httpd_req_get_hdr_value_str(request, "Range", header, sizeof(header));

    if (result == ESP_ERR_NOT_FOUND)
    {
        *range = (web_page_range_t){.first = 0, .size = file_size, .is_whole_file = true};
        return true;
    }

    long first;
    long last;
    if (result != ESP_OK || strncmp(header, UNIT, strlen(UNIT)) != 0 ||
        !read_part(&header[strlen(UNIT)], file_size, &first, &last) || first > last)
    {
        return false;
    }

    long size = last - first + 1;
    *range = (web_page_range_t){
        .first = first,
        .size = size < MAX_PART_SIZE ? size : MAX_PART_SIZE,
    };
    return true;
}
