#include "web_page.h"

#include <stdbool.h>
#include <stddef.h>

#include <esp_http_server.h>

#include "network.h"
#include "web_page_access.h"
#include "web_page_alone.h"
#include "web_page_assets.h"
#include "web_page_change.h"
#include "web_page_drive.h"
#include "web_page_file.h"
#include "web_page_firmware.h"
#include "web_page_hostname.h"
#include "web_page_json.h"
#include "web_page_list.h"
#include "web_page_logs.h"
#include "web_page_logs_live.h"
#include "web_page_media.h"
#include "web_page_pairing.h"
#include "web_page_screen.h"
#include "web_page_send.h"
#include "web_page_setup.h"
#include "web_page_status.h"

#define TASK_STACK_SIZE 10240
#define MAX_WAIT_S      10 // for data from a slow connection
#define SETUP_URL       "http://192.168.4.1/"

/**
 * @brief A function that answers a request.
 */
typedef esp_err_t (*handler_t)(httpd_req_t* request);

/**
 * @brief Check the key of the browser, and then answer the request.
 *
 * The real handler is in user_ctx of the route.
 */
static esp_err_t handle_with_key(httpd_req_t* request)
{
    if (!web_page_access_is_given(request))
    {
        return web_page_json_send_error(
            request, WEB_PAGE_JSON_NO_KEY, "Press the button on the stick first."
        );
    }

    handler_t handler = request->user_ctx;
    return handler(request);
}

/**
 * @brief Send phones to the setup page. They open other addresses to test the network.
 */
static esp_err_t handle_not_found(httpd_req_t* request, httpd_err_code_t error)
{
    if (network_get_state() != NETWORK_STATE_SETUP)
    {
        return httpd_resp_send_404(request);
    }

    httpd_resp_set_status(request, "302 Found");
    httpd_resp_set_hdr(request, "Location", SETUP_URL);
    return httpd_resp_send(request, NULL, 0);
}

static esp_err_t handle_get_asset(httpd_req_t* request)
{
    esp_err_t result = web_page_assets_handle_get(request);
    return result == ESP_ERR_NOT_FOUND ? handle_not_found(request, HTTPD_404_NOT_FOUND) : result;
}

// These addresses work without a key. Some of them check themselves if the request is allowed.
#define OPEN_ROUTE(URI, METHOD, HANDLER) {.uri = URI, .method = METHOD, .handler = HANDLER}

// These addresses only work with a key.
#define KEY_ROUTE(URI, METHOD, HANDLER)                                                            \
    {.uri = URI, .method = METHOD, .handler = handle_with_key, .user_ctx = HANDLER}

// Which function answers which address. The first one that fits is used.
static const httpd_uri_t s_routes[] = {
    OPEN_ROUTE("/api/status", HTTP_GET, web_page_status_handle_get),
    OPEN_ROUTE("/api/access", HTTP_POST, web_page_access_handle_post),
    OPEN_ROUTE("/api/networks", HTTP_GET, web_page_setup_handle_get_networks),
    OPEN_ROUTE("/api/setup", HTTP_POST, web_page_setup_handle_post),
    OPEN_ROUTE("/api/pair", HTTP_POST, web_page_pairing_handle_post),
    OPEN_ROUTE("/api/media", HTTP_GET, web_page_media_handle_get),
    KEY_ROUTE("/api/files", HTTP_GET, web_page_list_handle_get),
    KEY_ROUTE("/api/file", HTTP_GET, web_page_file_handle_get),
    KEY_ROUTE("/api/file", HTTP_PUT, web_page_file_handle_put),
    KEY_ROUTE("/api/folder", HTTP_POST, web_page_change_handle_folder),
    KEY_ROUTE("/api/move", HTTP_POST, web_page_change_handle_move),
    KEY_ROUTE("/api/delete", HTTP_POST, web_page_change_handle_delete),
    KEY_ROUTE("/api/take", HTTP_POST, web_page_change_handle_take),
    KEY_ROUTE("/api/send", HTTP_POST, web_page_send_handle_post),
    KEY_ROUTE("/api/firmware", HTTP_GET, web_page_firmware_handle_get),
    KEY_ROUTE("/api/firmware/check", HTTP_POST, web_page_firmware_handle_check),
    KEY_ROUTE("/api/firmware/update", HTTP_POST, web_page_firmware_handle_update),
    KEY_ROUTE("/api/logs", HTTP_GET, web_page_logs_handle_get),
    KEY_ROUTE("/api/logs/all", HTTP_GET, web_page_logs_handle_get_all),
    {.uri = "/api/logs/live",
     .method = HTTP_GET,
     .handler = web_page_logs_live_handle_message, // checks the key in the first message
     .is_websocket = true},
    KEY_ROUTE("/api/name", HTTP_POST, web_page_alone_handle_name),
    KEY_ROUTE("/api/disconnect", HTTP_POST, web_page_alone_handle_disconnect),
    KEY_ROUTE("/api/hostname", HTTP_POST, web_page_hostname_handle_post),
    KEY_ROUTE("/api/screen", HTTP_POST, web_page_screen_handle_post),
    KEY_ROUTE("/api/screen/picture", HTTP_GET, web_page_screen_handle_get_picture),
    KEY_ROUTE("/api/reconnect", HTTP_POST, web_page_change_handle_reconnect),
    KEY_ROUTE("/api/sync", HTTP_POST, web_page_change_handle_sync),
    OPEN_ROUTE("/*", HTTP_GET, handle_get_asset),
};

#define ROUTE_COUNT (sizeof(s_routes) / sizeof(s_routes[0]))

void web_page_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = TASK_STACK_SIZE;
    config.lru_purge_enable = true; // close the oldest connection if there are too many
    config.recv_wait_timeout = MAX_WAIT_S;
    config.send_wait_timeout = MAX_WAIT_S;
    config.max_uri_handlers = ROUTE_COUNT;
    config.uri_match_fn = httpd_uri_match_wildcard; // for the "*" in the last route

    httpd_handle_t server;
    ESP_ERROR_CHECK(httpd_start(&server, &config));
    web_page_drive_start(server);

    for (size_t i = 0; i < ROUTE_COUNT; i++)
    {
        ESP_ERROR_CHECK(httpd_register_uri_handler(server, &s_routes[i]));
    }

    httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, handle_not_found);
}
