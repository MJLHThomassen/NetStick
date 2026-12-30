#ifndef WEB_PAGE_SETUP_H
#define WEB_PAGE_SETUP_H

#include <esp_http_server.h>

// The requests for the Wi-Fi setup. They work on the setup network, and
// for a browser that has the key.

/**
 * @brief Answer GET /api/networks: a list of Wi-Fi networks.
 */
esp_err_t web_page_setup_handle_get_networks(httpd_req_t* request);

/**
 * @brief Answer POST /api/setup: save the Wi-Fi network and the pairing, and restart.
 */
esp_err_t web_page_setup_handle_post(httpd_req_t* request);

#endif // WEB_PAGE_SETUP_H
