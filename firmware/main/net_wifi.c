// Wi-Fi: connects to the saved network, or opens a setup network.
// Based on Embroidery Connect, see THIRD-PARTY-NOTICES.md.
#include "net.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "mdns.h"
#include "sdkconfig.h"
#include "settings.h"

static const char *TAG = "net";

#define CONNECT_TIMEOUT_S 20
#define RETRY_S           60

static volatile net_state_t s_state = NET_CONNECTING;
static volatile bool s_ap_up;
static volatile bool s_scanning;
static volatile uint8_t s_last_reason;
static bool s_have_wifi;
static bool s_mdns_ready;
static char s_hostname[20];
static char s_setup_ssid[20];
static SemaphoreHandle_t s_lock;
static esp_netif_t *s_netif;

/**
 * Turn a DNS question into an answer that points to the stick. This makes phones open the setup page.
 * @return Length of the answer, or 0 to ignore the question
 */
static size_t dns_build_reply(uint8_t *buf, size_t len, size_t cap)
{
    if (len < 12) {
        return 0;
    }
    uint16_t flags = (uint16_t)((buf[2] << 8) | buf[3]);
    if ((flags & 0x8000) || ((flags >> 11) & 0x0F) != 0) {
        return 0;
    }
    if (((buf[4] << 8) | buf[5]) != 1) {
        return 0;
    }

    size_t pos = 12;
    for (;;) {
        if (pos >= len) {
            return 0;
        }
        uint8_t label = buf[pos];
        if (label == 0) {
            pos++;
            break;
        }
        if (label & 0xC0) {
            return 0;
        }
        pos += 1 + (size_t)label;
    }
    if (pos + 4 > len) {
        return 0;
    }
    uint16_t qtype = (uint16_t)((buf[pos] << 8) | buf[pos + 1]);
    size_t qend = pos + 4;
    if (qend + 16 > cap) {
        return 0;
    }

    bool answer = qtype == 1;
    buf[2] = (uint8_t)(0x80 | (buf[2] & 0x01));
    buf[3] = 0x80;
    buf[6] = 0;
    buf[7] = answer ? 1 : 0;
    buf[8] = buf[9] = buf[10] = buf[11] = 0;
    if (!answer) {
        return qend;
    }

    static const uint8_t rr[] = {0xC0, 0x0C, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x3C, 0x00, 0x04, 192, 168, 4, 1};
    memcpy(buf + qend, rr, sizeof rr);
    return qend + sizeof rr;
}

static void dns_task(void *arg)
{
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(53),
        .sin_addr.s_addr = htonl(INADDR_ANY),
    };
    if (sock < 0 || bind(sock, (struct sockaddr *)&addr, sizeof addr) < 0) {
        ESP_LOGE(TAG, "can't start DNS for the setup page");
        if (sock >= 0) {
            close(sock);
        }
        vTaskDelete(NULL);
    }
    uint8_t buf[512];
    for (;;) {
        struct sockaddr_in from;
        socklen_t from_len = sizeof from;
        int n = recvfrom(sock, buf, sizeof buf, 0, (struct sockaddr *)&from, &from_len);
        // Only answer while the setup network is open.
        size_t size = n > 0 && s_ap_up ? dns_build_reply(buf, (size_t)n, sizeof buf) : 0;
        if (size > 0) {
            sendto(sock, buf, size, 0, (struct sockaddr *)&from, from_len);
        } else if (n <= 0) {
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

static void limit_power(void)
{
    // Short power peaks from Wi-Fi can restart the stick on a weak USB port.
    esp_wifi_set_max_tx_power(CONFIG_NETSTICK_WIFI_POWER);
}

static void open_setup_network(void)
{
    static bool dns_started;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (!s_ap_up && s_state != NET_ONLINE) {
        wifi_config_t ap = {.ap = {.channel = 1, .max_connection = 4, .authmode = WIFI_AUTH_OPEN}};
        ap.ap.ssid_len = (uint8_t)strlen(s_setup_ssid);
        memcpy(ap.ap.ssid, s_setup_ssid, ap.ap.ssid_len);
        if (esp_wifi_set_mode(WIFI_MODE_APSTA) == ESP_OK && esp_wifi_set_config(WIFI_IF_AP, &ap) == ESP_OK) {
            limit_power();
            s_ap_up = true;
            s_state = NET_SETUP;
            if (!dns_started) {
                dns_started = xTaskCreate(dns_task, "dns", 3584, NULL, 3, NULL) == pdPASS;
            }
            ESP_LOGI(TAG, "setup network \"%s\" is open", s_setup_ssid);
        } else {
            ESP_LOGE(TAG, "can't open the setup network");
        }
    }
    xSemaphoreGive(s_lock);
}

static void go_online(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_state = NET_ONLINE;
    if (s_ap_up) {
        s_ap_up = false;
        esp_wifi_set_mode(WIFI_MODE_STA);
        limit_power();
    }
    if (!s_mdns_ready && mdns_init() == ESP_OK) {
        mdns_hostname_set(s_hostname);
        mdns_instance_name_set("NetStick");
        mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0);
        s_mdns_ready = true;
    }
    xSemaphoreGive(s_lock);
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_have_wifi) {
            esp_wifi_connect();
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *event = data;
        ESP_LOGW(TAG, "disconnected, reason %d", event->reason);
        // These two come after the real reason, so ignore them.
        if (event->reason != WIFI_REASON_CONNECTION_FAIL && event->reason != WIFI_REASON_ASSOC_LEAVE) {
            s_last_reason = event->reason;
        }
        if (s_state == NET_ONLINE) {
            s_state = NET_CONNECTING;
        }
        // Connecting disturbs the setup network, so watch_task does it less often while that is open.
        if (s_have_wifi && !s_scanning && !s_ap_up) {
            esp_wifi_connect();
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *event = data;
        ESP_LOGI(TAG, "online, http://%s.local or http://" IPSTR, s_hostname, IP2STR(&event->ip_info.ip));
        s_last_reason = 0;
        go_online();
    }
}

/** Open the setup network when Wi-Fi is gone for too long, and keep trying to connect. */
static void watch_task(void *arg)
{
    int seconds = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (s_state == NET_ONLINE || !s_have_wifi) {
            seconds = 0;
            continue;
        }
        seconds++;
        if (!s_ap_up) {
            if (seconds >= CONNECT_TIMEOUT_S) {
                open_setup_network();
                seconds = 0;
            }
            continue;
        }
        wifi_sta_list_t phones;
        if (esp_wifi_ap_get_sta_list(&phones) == ESP_OK && phones.num > 0) {
            seconds = 0; // somebody is using the setup page
        } else if (seconds >= RETRY_S) {
            seconds = 0;
            esp_wifi_connect();
        }
    }
}

void net_start(void)
{
    s_lock = xSemaphoreCreateMutex();
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA));
    snprintf(s_hostname, sizeof s_hostname, "netstick-%02x%02x", mac[4], mac[5]);
    snprintf(s_setup_ssid, sizeof s_setup_ssid, "NetStick-%02X%02X", mac[4], mac[5]);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    s_netif = esp_netif_create_default_wifi_sta();
    esp_netif_set_hostname(s_netif, s_hostname);
    esp_netif_create_default_wifi_ap();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    char ssid[SSID_MAX + 1], pass[PASS_MAX + 1];
    s_have_wifi = settings_get(SET_SSID, ssid, sizeof ssid);
    if (s_have_wifi) {
        settings_get(SET_PASS, pass, sizeof pass);
        wifi_config_t sta = {0};
        memcpy(sta.sta.ssid, ssid, strlen(ssid));
        memcpy(sta.sta.password, pass, strlen(pass));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta));
    }
    ESP_ERROR_CHECK(esp_wifi_start());
    limit_power();
    if (!s_have_wifi) {
        open_setup_network();
    }
    xTaskCreate(watch_task, "net_watch", 3072, NULL, 3, NULL);
}

net_state_t net_state(void)
{
    return s_state;
}

const char *net_error(void)
{
    switch (s_last_reason) {
    case 0:
        return NULL;
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_MIC_FAILURE:
    case WIFI_REASON_AUTH_FAIL:
        return "The Wi-Fi password is probably wrong.";
    case WIFI_REASON_NO_AP_FOUND:
        return "The Wi-Fi network was not found. It has to be a 2.4 GHz network.";
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
        return "The stick doesn't support the security of this Wi-Fi network. Use WPA2 or WPA3.";
    default:
        return "The stick can't connect to the Wi-Fi network.";
    }
}

const char *net_hostname(void)
{
    return s_hostname;
}

void net_ip(char *ip, size_t size)
{
    esp_netif_ip_info_t info;
    ip[0] = '\0';
    if (s_state == NET_ONLINE && esp_netif_get_ip_info(s_netif, &info) == ESP_OK) {
        snprintf(ip, size, IPSTR, IP2STR(&info.ip));
    }
}

static int by_strength(const void *a, const void *b)
{
    return ((const wifi_ap_record_t *)b)->rssi - ((const wifi_ap_record_t *)a)->rssi;
}

int net_scan(net_network_t *list, int max)
{
    // Scanning doesn't work while the stick is connecting.
    s_scanning = true;
    if (s_have_wifi) {
        esp_wifi_disconnect();
    }
    esp_err_t err = ESP_FAIL;
    for (int i = 0; i < 3 && err != ESP_OK; i++) {
        vTaskDelay(pdMS_TO_TICKS(i * 300));
        err = esp_wifi_scan_start(NULL, true);
    }
    s_scanning = false;

    uint16_t found = 40;
    wifi_ap_record_t *records = err == ESP_OK ? calloc(found, sizeof *records) : NULL;
    if (!records || esp_wifi_scan_get_ap_records(&found, records) != ESP_OK) {
        esp_wifi_clear_ap_list();
        found = 0;
    }
    if (found > 0) {
        qsort(records, found, sizeof *records, by_strength);
    }
    int count = 0;
    for (int i = 0; i < found && count < max; i++) {
        const char *ssid = (const char *)records[i].ssid;
        bool skip = !ssid[0];
        for (int j = 0; j < count && !skip; j++) {
            skip = strcmp(list[j].ssid, ssid) == 0;
        }
        if (!skip) {
            strlcpy(list[count].ssid, ssid, sizeof list[count].ssid);
            list[count].rssi = records[i].rssi;
            list[count].open = records[i].authmode == WIFI_AUTH_OPEN;
            count++;
        }
    }
    free(records);
    return count;
}
