#include "web_page.h"

#include <stddef.h>

#include <esp_http_server.h>

#include "network.h"
#include "web_page_pairing.h"
#include "web_page_setup.h"
#include "web_page_status.h"

#define TASK_STACK_SIZE 8192
#define SETUP_URL       "http://192.168.4.1/"

// The build puts index.html in the firmware. This is where it starts.
extern const char s_index_html[] asm("_binary_index_html_start");

static esp_err_t handle_get_page(httpd_req_t* request)
{
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-cache");
    httpd_resp_set_hdr(request, "X-Frame-Options", "DENY"); // don't show this in another website
    return httpd_resp_sendstr(request, s_index_html);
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

// Which function answers which address.
static const httpd_uri_t s_routes[] = {
    {.uri = "/", .method = HTTP_GET, .handler = handle_get_page},
    {.uri = "/api/status", .method = HTTP_GET, .handler = web_page_status_handle_get},
    {.uri = "/api/networks", .method = HTTP_GET, .handler = web_page_setup_handle_get_networks},
    {.uri = "/api/setup", .method = HTTP_POST, .handler = web_page_setup_handle_post},
    {.uri = "/api/pair", .method = HTTP_POST, .handler = web_page_pairing_handle_post},
};

void web_page_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = TASK_STACK_SIZE;
    config.lru_purge_enable = true; // close the oldest connection if there are too many

    httpd_handle_t server;
    ESP_ERROR_CHECK(httpd_start(&server, &config));

    size_t route_count = sizeof(s_routes) / sizeof(s_routes[0]);
    for (size_t i = 0; i < route_count; i++)
    {
        ESP_ERROR_CHECK(httpd_register_uri_handler(server, &s_routes[i]));
    }

    httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, handle_not_found);
}
