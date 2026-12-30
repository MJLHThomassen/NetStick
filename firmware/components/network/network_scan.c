#include "network_scan.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "network_wifi.h"

#define SCAN_ATTEMPTS 3
#define SCAN_RETRY_MS 300
#define MAX_RECORDS   40

/**
 * @brief Search for networks. ESP-IDF keeps the result.
 */
static bool scan(void)
{
    esp_err_t result = ESP_FAIL;

    network_wifi_pause();
    for (int attempt = 0; attempt < SCAN_ATTEMPTS && result != ESP_OK; attempt++)
    {
        vTaskDelay(pdMS_TO_TICKS(attempt * SCAN_RETRY_MS));
        result = esp_wifi_scan_start(NULL, true);
    }
    network_wifi_resume();

    return result == ESP_OK;
}

/**
 * @brief Compare two networks for qsort(), so that the strongest comes first.
 */
static int compare_signal(const void* a, const void* b)
{
    const wifi_ap_record_t* first = a;
    const wifi_ap_record_t* second = b;
    return second->rssi - first->rssi;
}

static bool is_in_results(const network_scan_result_t* results, int count, const char* name)
{
    for (int i = 0; i < count; i++)
    {
        if (strcmp(results[i].name, name) == 0)
        {
            return true;
        }
    }

    return false;
}

/**
 * @brief Copy the networks to the results. Skips networks without a name, and double names.
 *
 * @return The number of results
 */
static int copy_results(
    const wifi_ap_record_t* records,
    int record_count,
    network_scan_result_t* results,
    int max_results
)
{
    int count = 0;

    for (int i = 0; i < record_count && count < max_results; i++)
    {
        const char* name = (const char*)records[i].ssid;
        if (name[0] == '\0' || is_in_results(results, count, name))
        {
            continue;
        }

        strlcpy(results[count].name, name, sizeof(results[count].name));
        results[count].signal_dbm = records[i].rssi;
        results[count].is_open = records[i].authmode == WIFI_AUTH_OPEN;
        count++;
    }

    return count;
}

int network_scan_run(network_scan_result_t* results, int max_results)
{
    if (!scan())
    {
        return 0;
    }

    uint16_t record_count = MAX_RECORDS;
    wifi_ap_record_t* records = calloc(MAX_RECORDS, sizeof(*records));

    if (records == NULL || esp_wifi_scan_get_ap_records(&record_count, records) != ESP_OK)
    {
        esp_wifi_clear_ap_list(); // free the memory that ESP-IDF uses for the result
        free(records);
        return 0;
    }

    qsort(records, record_count, sizeof(*records), compare_signal);
    int count = copy_results(records, record_count, results, max_results);
    free(records);
    return count;
}
