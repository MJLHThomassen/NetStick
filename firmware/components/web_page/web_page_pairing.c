#include "web_page_pairing.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <esp_timer.h>

#include "settings.h"
#include "sync.h"
#include "web_page.h"
#include "web_page_access.h"
#include "web_page_json.h"

#define ALLOW_PAIRING_US (5 * 60 * 1000000LL) // 5 minutes

static volatile int64_t s_allowed_until_us;

static bool is_space(char letter)
{
    return isspace((unsigned char)letter) != 0;
}

/**
 * @brief Clean up the address that the user typed.
 *
 * Removes spaces, and slashes at the end. "http://" and "https://" can be missing.
 *
 * @return false if the address is too long
 */
static bool clean_address(const char* input, char* address, size_t size)
{
    while (is_space(*input))
    {
        input++;
    }

    size_t length = strlcpy(address, input, size);
    if (length >= size)
    {
        return false;
    }

    while (length > 0 && (address[length - 1] == '/' || is_space(address[length - 1])))
    {
        length--;
        address[length] = '\0';
    }

    return true;
}

/**
 * @brief Get the part of an address after "http://" or "https://", if it has that.
 *
 * @return An empty text if the address starts with something else, like "ftp://"
 */
static const char* get_host(const char* address)
{
    const char* const starts[] = {"http://", "https://"};

    for (int i = 0; i < 2; i++)
    {
        size_t length = strlen(starts[i]);
        if (strncmp(address, starts[i], length) == 0)
        {
            return &address[length];
        }
    }

    return strstr(address, "://") == NULL ? address : "";
}

static bool is_address_valid(const char* address)
{
    bool has_wrong_letters = strpbrk(address, " \t\r\n\"<>") != NULL;
    return get_host(address)[0] != '\0' && !has_wrong_letters;
}

void web_page_allow_pairing(void)
{
    s_allowed_until_us = esp_timer_get_time() + ALLOW_PAIRING_US;
}

bool web_page_pairing_is_allowed(void)
{
    char token[SETTINGS_TOKEN_SIZE];
    bool is_paired = settings_read(SETTINGS_KEY_TOKEN, token, sizeof(token));

    // Without a server, others on the network must not be able to connect the stick to theirs.
    sync_state_t state = sync_get_state();
    bool needs_server = !is_paired && state != SYNC_STATE_ALONE;

    return needs_server || state == SYNC_STATE_REMOVED || esp_timer_get_time() < s_allowed_until_us;
}

const char* web_page_pairing_save(const cJSON* json)
{
    char server[SETTINGS_SERVER_SIZE];
    if (!clean_address(web_page_json_get_text(json, "server"), server, sizeof(server)))
    {
        return "The server address is too long.";
    }

    if (!is_address_valid(server))
    {
        return "Enter the address of your server, for example 192.168.1.10:7842";
    }

    const char* code = web_page_json_get_text(json, "code");
    if (code[0] == '\0' || strlen(code) >= SETTINGS_CODE_SIZE)
    {
        return "Enter the pairing code from the dashboard.";
    }

    // The code comes last, because the stick starts to pair when there is a code.
    if (!settings_remove(SETTINGS_KEY_NEW_CERTIFICATE) ||
        !settings_save(SETTINGS_KEY_NEW_SERVER, server) ||
        !settings_save(SETTINGS_KEY_NEW_CODE, code))
    {
        return "The stick can't save this.";
    }

    return NULL;
}

esp_err_t web_page_pairing_handle_post(httpd_req_t* request)
{
    if (!web_page_pairing_is_allowed() && !web_page_access_is_given(request))
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_FORBIDDEN, "Press the button on the stick first."
        );
    }

    cJSON* json = web_page_json_receive(request);
    if (json == NULL)
    {
        return ESP_OK; // the error is already sent
    }

    const char* problem = web_page_pairing_save(json);
    cJSON_Delete(json);
    if (problem != NULL)
    {
        return web_page_json_send_error(request, WEB_PAGE_JSON_BAD_REQUEST, problem);
    }

    s_allowed_until_us = 0;
    sync_run_now();
    return web_page_json_send_ok(request);
}
