// Replaces Wi-Fi in the emulator with a simulated network cable. It also has a web server on port 81
// that lets the tests look at the drive and change files on it, like a machine would do over USB.
#include "net.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "esp_eth.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_netif.h"
#include "mbedtls/sha256.h"
#include "storage.h"

static volatile bool s_online;
static esp_netif_t *s_netif;

static void on_ip(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    s_online = true;
}

/** Send "<sha256> <path>" for every file in a folder. */
static void send_files(httpd_req_t *req, char *path)
{
    DIR *dir = opendir(path);
    struct dirent *entry;
    size_t length = strlen(path);
    while (dir && (entry = readdir(dir))) {
        snprintf(path + length, 200 - length, "/%s", entry->d_name);
        if (entry->d_type == DT_DIR) {
            httpd_resp_sendstr_chunk(req, "folder ");
            httpd_resp_sendstr_chunk(req, path + strlen(STORAGE_MOUNT "/"));
            httpd_resp_sendstr_chunk(req, "\n");
            send_files(req, path);
        } else {
            uint8_t data[512], digest[32];
            mbedtls_sha256_context sha;
            mbedtls_sha256_init(&sha);
            mbedtls_sha256_starts(&sha, 0);
            FILE *file = fopen(path, "rb");
            size_t size;
            while (file && (size = fread(data, 1, sizeof data, file)) > 0) {
                mbedtls_sha256_update(&sha, data, size);
            }
            if (file) {
                fclose(file);
            }
            mbedtls_sha256_finish(&sha, digest);
            char hex[66];
            for (int i = 0; i < 32; i++) {
                snprintf(hex + i * 2, 3, "%02x", digest[i]);
            }
            httpd_resp_sendstr_chunk(req, hex);
            httpd_resp_sendstr_chunk(req, " ");
            httpd_resp_sendstr_chunk(req, path + strlen(STORAGE_MOUNT "/"));
            httpd_resp_sendstr_chunk(req, "\n");
        }
        path[length] = '\0';
    }
    if (dir) {
        closedir(dir);
    }
}

static esp_err_t get_files(httpd_req_t *req)
{
    if (storage_taken() || !storage_take()) {
        httpd_resp_set_status(req, "503 Busy");
        return httpd_resp_send(req, NULL, 0);
    }
    char path[200] = STORAGE_MOUNT;
    send_files(req, path);
    storage_give(false);
    return httpd_resp_send_chunk(req, NULL, 0);
}

/** Write a small file. An empty file removes it. */
static esp_err_t post_file(httpd_req_t *req)
{
    char path[200], data[512];
    snprintf(path, sizeof path, STORAGE_MOUNT "/%.100s", req->uri + strlen("/files/"));
    int size = httpd_req_recv(req, data, sizeof data);
    if (storage_taken() || !storage_take()) {
        httpd_resp_set_status(req, "503 Busy");
        return httpd_resp_send(req, NULL, 0);
    }
    if (size > 0) {
        FILE *file = fopen(path, "wb");
        if (file) {
            fwrite(data, 1, (size_t)size, file);
            fclose(file);
        }
    } else {
        unlink(path);
    }
    storage_give(true);
    return httpd_resp_send(req, NULL, 0);
}

static void start_test_server(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 81;
    config.ctrl_port++;
    config.stack_size = 8192;
    config.uri_match_fn = httpd_uri_match_wildcard;
    httpd_handle_t server;
    ESP_ERROR_CHECK(httpd_start(&server, &config));
    const httpd_uri_t list = {.uri = "/files", .method = HTTP_GET, .handler = get_files};
    const httpd_uri_t write = {.uri = "/files/*", .method = HTTP_POST, .handler = post_file};
    httpd_register_uri_handler(server, &list);
    httpd_register_uri_handler(server, &write);
}

void net_start(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_config_t config = ESP_NETIF_DEFAULT_ETH();
    s_netif = esp_netif_new(&config);

    eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
    phy_config.autonego_timeout_ms = 100;
    esp_eth_config_t eth_config =
        ETH_DEFAULT_CONFIG(esp_eth_mac_new_openeth(&mac_config), esp_eth_phy_new_dp83848(&phy_config));
    esp_eth_handle_t eth;
    ESP_ERROR_CHECK(esp_eth_driver_install(&eth_config, &eth));
    ESP_ERROR_CHECK(esp_netif_attach(s_netif, esp_eth_new_netif_glue(eth)));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, on_ip, NULL));
    ESP_ERROR_CHECK(esp_eth_start(eth));
    start_test_server();
}

net_state_t net_state(void)
{
    return s_online ? NET_ONLINE : NET_CONNECTING;
}

const char *net_error(void)
{
    return NULL;
}

const char *net_hostname(void)
{
    return "netstick-qemu";
}

void net_ip(char *ip, size_t size)
{
    esp_netif_ip_info_t info = {0};
    esp_netif_get_ip_info(s_netif, &info);
    snprintf(ip, size, IPSTR, IP2STR(&info.ip));
}

int net_scan(net_network_t *list, int max)
{
    return 0;
}
