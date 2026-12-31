#include "web_page_url.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Read a letter that is written as %, and two digits in base 16.
 *
 * @param[in] text For example "%2F", which is a slash
 * @param[out] letter Gets the letter
 *
 * @return false if the text is something else
 */
static bool decode_letter(const char* text, char* letter)
{
    if (text[0] != '%' || !isxdigit((unsigned char)text[1]) || !isxdigit((unsigned char)text[2]))
    {
        return false;
    }

    const char digits[] = {text[1], text[2], '\0'};
    *letter = (char)strtol(digits, NULL, 16);
    return true;
}

/**
 * @brief Decode a text from an address.
 *
 * @return false if it doesn't fit
 */
static bool decode(const char* input, char* output, size_t size)
{
    size_t length = 0;

    while (*input != '\0')
    {
        if (length + 1 >= size)
        {
            return false;
        }

        bool is_encoded = decode_letter(input, &output[length]);
        if (!is_encoded)
        {
            output[length] = *input;
        }

        input += is_encoded ? 3 : 1;
        length++;
    }

    output[length] = '\0';
    return true;
}

bool web_page_url_get_path(httpd_req_t* request, char* path, size_t size)
{
    size_t query_size = httpd_req_get_url_query_len(request) + 1;
    char* query = malloc(query_size);
    char* value = malloc(query_size);

    bool ok = query != NULL && value != NULL &&
              httpd_req_get_url_query_str(request, query, query_size) == ESP_OK &&
              httpd_query_key_value(query, "path", value, query_size) == ESP_OK &&
              decode(value, path, size);

    free(query);
    free(value);
    return ok;
}
