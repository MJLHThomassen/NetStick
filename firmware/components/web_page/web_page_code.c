#include "web_page_code.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <esp_timer.h>
#include <freertos/FreeRTOS.h>

#include "web_page.h"

#define US_PER_SECOND 1000000LL
#define VALID_S       60
#define CODE_LENGTH   32
#define MAX_TRIES     3

// The sync task saves the code, and the web server checks it.
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static char s_code[CODE_LENGTH + 1]; // empty if there is no code
static int64_t s_valid_until_us;
static int s_tries_left;

bool web_page_code_is_same(const char* a, const char* b)
{
    size_t length = strlen(a);
    if (length != strlen(b))
    {
        return false;
    }

    uint8_t difference = 0;
    for (size_t i = 0; i < length; i++)
    {
        difference |= (uint8_t)(a[i] ^ b[i]);
    }

    return difference == 0;
}

bool web_page_allow_code(const char* code)
{
    if (strlen(code) != CODE_LENGTH)
    {
        return false;
    }

    const int64_t valid_until_us = esp_timer_get_time() + VALID_S * US_PER_SECOND;

    taskENTER_CRITICAL(&s_lock);
    memcpy(s_code, code, sizeof(s_code));
    s_valid_until_us = valid_until_us;
    s_tries_left = MAX_TRIES;
    taskEXIT_CRITICAL(&s_lock);
    return true;
}

bool web_page_code_use(const char* code)
{
    const int64_t now_us = esp_timer_get_time();

    taskENTER_CRITICAL(&s_lock);
    bool has_code = s_code[0] != '\0' && now_us < s_valid_until_us;
    bool is_right = has_code && web_page_code_is_same(code, s_code);

    s_tries_left--;
    if (is_right || s_tries_left <= 0)
    {
        s_code[0] = '\0';
    }
    taskEXIT_CRITICAL(&s_lock);
    return is_right;
}
