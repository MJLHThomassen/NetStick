#include "web_page_logs_live.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <cJSON.h>
#include <esp_timer.h>

#include "logs.h"
#include "web_page_access.h"
#include "web_page_json.h"
#include "web_page_logs.h"

#define MESSAGE_SIZE   128
#define CHECK_EVERY_US (250 * 1000)

static httpd_handle_t s_server;
static esp_timer_handle_t s_timer;
static uint32_t s_checked_id; // the newest line at the last check
static volatile bool s_is_check_waiting;

/**
 * @brief Send the lines that a page doesn't have yet.
 *
 * @param[in] socket The connection with the page
 * @param[in,out] sent_id The last line that the page has
 */
static void send_new_lines(int socket, uint32_t* sent_id)
{
    logs_line_t line;
    while (logs_get_next(*sent_id, &line))
    {
        char* text = web_page_logs_make_json(&line);
        if (text == NULL)
        {
            return; // try again at the next check
        }

        httpd_ws_frame_t frame = {
            .type = HTTPD_WS_TYPE_TEXT, .payload = (uint8_t*)text, .len = strlen(text)
        };
        esp_err_t result = httpd_ws_send_frame_async(s_server, socket, &frame);
        cJSON_free(text);
        if (result != ESP_OK)
        {
            httpd_sess_trigger_close(s_server, socket);
            return;
        }
        *sent_id = line.id;
    }
}

/**
 * @brief Send new lines to every open Logs tab. This runs in the task of the web server.
 */
static void send_to_all(void* argument)
{
    s_is_check_waiting = false;
    s_checked_id = logs_get_newest_id();

    int sockets[CONFIG_LWIP_MAX_SOCKETS];
    size_t count = CONFIG_LWIP_MAX_SOCKETS;
    if (httpd_get_client_list(s_server, &count, sockets) != ESP_OK)
    {
        return;
    }

    bool is_used = false;
    for (size_t i = 0; i < count; i++)
    {
        // Only a websocket that sent the right key has a number here.
        uint32_t* sent_id = httpd_sess_get_ctx(s_server, sockets[i]);
        if (sent_id != NULL &&
            httpd_ws_get_fd_info(s_server, sockets[i]) == HTTPD_WS_CLIENT_WEBSOCKET)
        {
            is_used = true;
            send_new_lines(sockets[i], sent_id);
        }
    }

    if (!is_used)
    {
        esp_timer_stop(s_timer);
    }
}

/**
 * @brief Check if there are new lines. Sending is left to the web server, because it can take long.
 */
static void check(void* argument)
{
    if (!s_is_check_waiting && logs_get_newest_id() != s_checked_id)
    {
        s_is_check_waiting = true;
        if (httpd_queue_work(s_server, send_to_all, NULL) != ESP_OK)
        {
            s_is_check_waiting = false;
        }
    }
}

/**
 * @brief Start checking for new lines. Does nothing if that is already running.
 */
static bool start_timer(void)
{
    const esp_timer_create_args_t config = {.callback = check, .name = "logs_live"};
    if (s_timer == NULL && esp_timer_create(&config, &s_timer) != ESP_OK)
    {
        return false;
    }

    return esp_timer_is_active(s_timer) ||
           esp_timer_start_periodic(s_timer, CHECK_EVERY_US) == ESP_OK;
}

/**
 * @brief Read the first message of the page.
 *
 * @param[in] text The message
 * @param[out] after The last line that the page has
 *
 * @return true if the key is right
 */
static bool read_message(const char* text, uint32_t* after)
{
    cJSON* json = cJSON_Parse(text);
    bool ok = web_page_access_is_key(web_page_json_get_text(json, "key"));
    double number = cJSON_GetNumberValue(cJSON_GetObjectItem(json, "after"));
    cJSON_Delete(json);

    // The numbers start again after the stick was unplugged. Then the page needs all lines.
    *after = number > 0 && number <= logs_get_newest_id() ? (uint32_t)number : 0;
    return ok;
}

esp_err_t web_page_logs_live_handle_message(httpd_req_t* request)
{
    char text[MESSAGE_SIZE] = "";
    httpd_ws_frame_t frame = {.payload = (uint8_t*)text};
    uint32_t after;
    if (httpd_ws_recv_frame(request, &frame, sizeof(text) - 1) != ESP_OK ||
        !read_message(text, &after))
    {
        return ESP_FAIL; // closes the connection
    }

    uint32_t* sent_id = malloc(sizeof(*sent_id));
    if (sent_id == NULL)
    {
        return ESP_FAIL;
    }
    *sent_id = after;
    httpd_sess_set_ctx(request->handle, httpd_req_to_sockfd(request), sent_id, free);

    s_server = request->handle;
    s_checked_id = after; // so that the next check sends the lines after this one
    return start_timer() ? ESP_OK : ESP_FAIL;
}
