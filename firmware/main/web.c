// The web page of the stick, for Wi-Fi and pairing.
#include "web.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "net.h"
#include "sdkconfig.h"
#include "settings.h"
#include "storage.h"
#include "sync.h"

#define ALLOW_PAIRING_US (5 * 60 * 1000000LL)
#define SETUP_URL        "http://192.168.4.1/"

extern const char index_html[] asm("_binary_index_html_start");

static volatile int64_t s_allow_until;

void web_allow_pairing(void)
{
    s_allow_until = esp_timer_get_time() + ALLOW_PAIRING_US;
}

/** Someone else on the network must not be able to take over a paired stick. */
static bool may_pair(void)
{
    char token[TOKEN_MAX + 1];
    return !settings_get(SET_TOKEN, token, sizeof token) || sync_state() == SYNC_REMOVED ||
           esp_timer_get_time() < s_allow_until;
}

static esp_err_t send_json(httpd_req_t *req, cJSON *json)
{
    char *text = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t err = httpd_resp_sendstr(req, text ? text : "{}");
    cJSON_free(text);
    return err;
}

static esp_err_t send_error(httpd_req_t *req, const char *status, const char *message)
{
    httpd_resp_set_status(req, status);
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "error", message);
    return send_json(req, json);
}

/**
 * Read the JSON from a request.
 * @return NULL if it is not valid. The error is already sent then.
 */
static cJSON *read_json(httpd_req_t *req)
{
    // Browsers don't let other websites send this content type to the stick.
    char type[40] = "";
    httpd_req_get_hdr_value_str(req, "Content-Type", type, sizeof type);
    char body[1025];
    size_t have = 0;
    cJSON *json = NULL;
    if (strncmp(type, "application/json", 16) == 0 && req->content_len < sizeof body) {
        while (have < req->content_len) {
            int size = httpd_req_recv(req, body + have, req->content_len - have);
            if (size <= 0) {
                return NULL;
            }
            have += (size_t)size;
        }
        body[have] = '\0';
        json = cJSON_Parse(body);
    }
    if (!json) {
        send_error(req, "400 Bad Request", "The stick doesn't understand this request.");
    }
    return json;
}

static const char *text_of(const cJSON *json, const char *key)
{
    const cJSON *item = cJSON_GetObjectItem(json, key);
    return cJSON_IsString(item) ? item->valuestring : "";
}

/**
 * Save the server address and pairing code for the next sync.
 * @return A message for the user if something is wrong, or NULL
 */
static const char *save_pairing(const cJSON *json)
{
    char server[SERVER_MAX + 1];
    const char *input = text_of(json, "server");
    const char *code = text_of(json, "code");
    while (isspace((unsigned char)*input)) {
        input++;
    }
    int written = snprintf(server, sizeof server, "%s%s", strstr(input, "://") ? "" : "http://", input);
    if (written >= (int)sizeof server) {
        return "The server address is too long.";
    }
    for (size_t end = strlen(server); end > 0 && (server[end - 1] == '/' || isspace((unsigned char)server[end - 1])); end--) {
        server[end - 1] = '\0';
    }
    const char *host = strncmp(server, "http://", 7) == 0 ? server + 7 : strncmp(server, "https://", 8) == 0 ? server + 8 : "";
    if (!host[0] || strpbrk(server, " \t\r\n\"<>")) {
        return "Enter the address of your server, for example http://192.168.1.10:8080";
    }
    if (!code[0] || strlen(code) > CODE_MAX) {
        return "Enter the pairing code from the dashboard.";
    }
    if (!settings_set(SET_NEW_SERVER, server) || !settings_set(SET_NEW_CODE, code)) {
        return "The stick can't save this.";
    }
    return NULL;
}

static esp_err_t get_page(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    httpd_resp_set_hdr(req, "X-Frame-Options", "DENY");
    return httpd_resp_sendstr(req, index_html);
}

static esp_err_t get_status(httpd_req_t *req)
{
    static const char *const states[] = {
        [SYNC_NOT_PAIRED] = "not_paired", [SYNC_PAIRING] = "pairing",   [SYNC_REMOVED] = "removed",
        [SYNC_CONNECTING] = "connecting", [SYNC_OFFLINE] = "offline",   [SYNC_WAITING] = "waiting",
        [SYNC_UPDATING] = "updating",     [SYNC_FAILED] = "failed",     [SYNC_OK] = "ok",
    };
    char message[200], name[NAME_MAX_LEN + 1], server[SERVER_MAX + 1], ssid[SSID_MAX + 1], ip[16];
    sync_state_t state = sync_message(message, sizeof message);
    settings_get(SET_NAME, name, sizeof name);
    if (!settings_get(SET_SERVER, server, sizeof server)) {
        settings_get(SET_NEW_SERVER, server, sizeof server);
    }
    settings_get(SET_SSID, ssid, sizeof ssid);
    net_ip(ip, sizeof ip);

    cJSON *json = cJSON_CreateObject();
    cJSON_AddBoolToObject(json, "setup", net_state() == NET_SETUP);
    cJSON_AddStringToObject(json, "state", states[state]);
    cJSON_AddStringToObject(json, "message", message);
    cJSON_AddStringToObject(json, "name", name);
    cJSON_AddStringToObject(json, "server", server);
    cJSON_AddBoolToObject(json, "mayPair", may_pair());
    cJSON_AddStringToObject(json, "ssid", ssid);
    cJSON_AddStringToObject(json, "wifiError", net_error() ? net_error() : "");
    cJSON_AddStringToObject(json, "hostname", net_hostname());
    cJSON_AddStringToObject(json, "ip", ip);
    cJSON_AddStringToObject(json, "storage", storage_name());
    cJSON_AddBoolToObject(json, "storageOk", storage_ok());
    cJSON_AddBoolToObject(json, "machine", storage_host_connected());
    cJSON_AddStringToObject(json, "board", CONFIG_NETSTICK_BOARD_NAME);
    cJSON_AddStringToObject(json, "firmware", esp_app_get_description()->version);
    return send_json(req, json);
}

static esp_err_t get_networks(httpd_req_t *req)
{
    if (net_state() != NET_SETUP) {
        return send_error(req, "403 Forbidden", "This only works on the setup network.");
    }
    net_network_t *list = calloc(20, sizeof *list);
    int count = list ? net_scan(list, 20) : 0;
    cJSON *json = cJSON_CreateArray();
    for (int i = 0; i < count; i++) {
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "ssid", list[i].ssid);
        cJSON_AddNumberToObject(item, "rssi", list[i].rssi);
        cJSON_AddBoolToObject(item, "open", list[i].open);
        cJSON_AddItemToArray(json, item);
    }
    free(list);
    return send_json(req, json);
}

static void restart_task(void *arg)
{
    vTaskDelay(pdMS_TO_TICKS(1500)); // time to send the answer
    while (storage_taken()) {
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    esp_restart();
}

static esp_err_t post_setup(httpd_req_t *req)
{
    if (net_state() != NET_SETUP) {
        return send_error(req, "403 Forbidden", "This only works on the setup network.");
    }
    cJSON *json = read_json(req);
    if (!json) {
        return ESP_OK;
    }
    const char *ssid = text_of(json, "ssid");
    const char *pass = text_of(json, "pass");
    const char *problem = NULL;
    if (!ssid[0] || strlen(ssid) > SSID_MAX) {
        problem = "Choose a Wi-Fi network.";
    } else if (strlen(pass) > PASS_MAX) {
        problem = "The Wi-Fi password is too long.";
    } else if (text_of(json, "code")[0] || !cJSON_IsTrue(cJSON_GetObjectItem(json, "keepPairing"))) {
        problem = save_pairing(json);
    }
    if (!problem && (!settings_set(SET_SSID, ssid) || !settings_set(SET_PASS, pass))) {
        problem = "The stick can't save this.";
    }
    cJSON_Delete(json);
    if (problem) {
        return send_error(req, "400 Bad Request", problem);
    }
    xTaskCreate(restart_task, "restart", 2048, NULL, 5, NULL);
    return send_json(req, cJSON_CreateObject());
}

static esp_err_t post_pair(httpd_req_t *req)
{
    if (!may_pair()) {
        return send_error(req, "403 Forbidden", "Press the button on the stick first.");
    }
    cJSON *json = read_json(req);
    if (!json) {
        return ESP_OK;
    }
    const char *problem = save_pairing(json);
    cJSON_Delete(json);
    if (problem) {
        return send_error(req, "400 Bad Request", problem);
    }
    s_allow_until = 0;
    sync_now();
    return send_json(req, cJSON_CreateObject());
}

/** Send phones to the setup page. They open other addresses to test the network. */
static esp_err_t not_found(httpd_req_t *req, httpd_err_code_t err)
{
    if (net_state() != NET_SETUP) {
        return httpd_resp_send_404(req);
    }
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", SETUP_URL);
    return httpd_resp_send(req, NULL, 0);
}

void web_start(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 8192;
    config.lru_purge_enable = true;
    httpd_handle_t server;
    ESP_ERROR_CHECK(httpd_start(&server, &config));
    const httpd_uri_t routes[] = {
        {.uri = "/", .method = HTTP_GET, .handler = get_page},
        {.uri = "/api/status", .method = HTTP_GET, .handler = get_status},
        {.uri = "/api/networks", .method = HTTP_GET, .handler = get_networks},
        {.uri = "/api/setup", .method = HTTP_POST, .handler = post_setup},
        {.uri = "/api/pair", .method = HTTP_POST, .handler = post_pair},
    };
    for (size_t i = 0; i < sizeof routes / sizeof routes[0]; i++) {
        ESP_ERROR_CHECK(httpd_register_uri_handler(server, &routes[i]));
    }
    httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, not_found);
}
