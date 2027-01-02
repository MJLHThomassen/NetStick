#include "logs.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <esp_log.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "logs_memory.h"

#define BUFFER_SIZE 320

static const char* TAG = "logs";

// Our own parts. Of other parts, like the Wi-Fi of ESP-IDF, we only keep warnings and errors.
static const char* const OWN_PARTS[] = {
    "button",
    "drive",
    "firmware",
    "github",
    "info",
    "logs",
    "network",
    "screen",
    "server",
    "settings",
    "status",
    "storage",
    "sync",
    "usb",
};

// Parts of ESP-IDF that write many technical lines when a connection fails. Our own parts already
// say what went wrong. The lines of the web server (httpd) can also have a key in them.
static const char* const IGNORED_TAGS[] = {
    "esp-tls",
    "esp-tls-mbedtls",
    "transport_base",
    "HTTP_CLIENT",
};

static vprintf_like_t s_print; // writes to the serial port
static SemaphoreHandle_t s_lock;
static char s_buffer[BUFFER_SIZE];

/**
 * @brief Get the level from the first letter of a line.
 *
 * @return false if this is not the start of a line
 */
static bool get_level(char letter, logs_level_t* level)
{
    switch (letter)
    {
        case 'I':
            *level = LOGS_LEVEL_INFO;
            return true;
        case 'W':
            *level = LOGS_LEVEL_WARNING;
            return true;
        case 'E':
            *level = LOGS_LEVEL_ERROR;
            return true;
        default:
            return false;
    }
}

static bool is_own_part(const char* tag, const char* part)
{
    if (strcmp(tag, "main") == 0)
    {
        return true; // but not "main_task", that is ESP-IDF
    }

    for (size_t i = 0; i < sizeof(OWN_PARTS) / sizeof(OWN_PARTS[0]); i++)
    {
        if (strcmp(part, OWN_PARTS[i]) == 0)
        {
            return true;
        }
    }

    return false;
}

/**
 * @brief Check if the log should have this line.
 *
 * @param[in] level The level of the line
 * @param[in] tag The name in the line, like "sync_file"
 * @param[in] part The first word of that name, like "sync"
 */
static bool should_keep(logs_level_t level, const char* tag, const char* part)
{
    if (strcmp(part, "httpd") == 0)
    {
        return false;
    }

    for (size_t i = 0; i < sizeof(IGNORED_TAGS) / sizeof(IGNORED_TAGS[0]); i++)
    {
        if (strcmp(tag, IGNORED_TAGS[i]) == 0)
        {
            return false;
        }
    }

    return level != LOGS_LEVEL_INFO || is_own_part(tag, part);
}

/**
 * @brief Keep a line that looks like "W (1234) sync_file: the text".
 *
 * @param[in] line The line. This function changes it
 */
static void keep_line(char* line)
{
    logs_level_t level;
    char* tag = strstr(line, ") ");
    if (!get_level(line[0], &level) || line[1] != ' ' || line[2] != '(' || tag == NULL)
    {
        return;
    }
    tag += 2;

    char* text = strchr(tag, ':');
    if (text == NULL)
    {
        return;
    }
    *text++ = '\0';
    text += strspn(text, " ");
    text[strcspn(text, "\r\n")] = '\0';

    // "sync_file" and "sync_move" are both the part "sync".
    char part[LOGS_PART_SIZE];
    snprintf(part, sizeof(part), "%.*s", (int)strcspn(tag, "_"), tag);

    if (should_keep(level, tag, part))
    {
        logs_memory_add(level, part, text);
    }
}

/**
 * @brief Print a line of the log, and keep it. ESP-IDF calls this for every line.
 */
static int print_and_keep(const char* format, va_list arguments)
{
    va_list copy;
    va_copy(copy, arguments);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    vsnprintf(s_buffer, sizeof(s_buffer), format, copy);
    keep_line(s_buffer);
    xSemaphoreGive(s_lock);
    va_end(copy);

    return s_print(format, arguments);
}

/**
 * @brief Write why the stick started. After a crash this is an error, so it is easy to find.
 */
static void log_reset_reason(void)
{
    esp_reset_reason_t reason = esp_reset_reason();
    switch (reason)
    {
        case ESP_RST_POWERON:
            ESP_LOGI(TAG, "the stick got power");
            break;
        case ESP_RST_SW:
            ESP_LOGI(TAG, "the stick restarted itself");
            break;
        case ESP_RST_PANIC:
            ESP_LOGE(TAG, "the stick crashed and restarted");
            break;
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:
            ESP_LOGE(TAG, "the stick hung and restarted");
            break;
        case ESP_RST_BROWNOUT:
            ESP_LOGE(TAG, "the USB port gave too little power, so the stick restarted");
            break;
        default:
            ESP_LOGI(TAG, "the stick restarted, reason %d", (int)reason);
            break;
    }
}

void logs_start(void)
{
    s_lock = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_lock != NULL ? ESP_OK : ESP_ERR_NO_MEM);

    logs_memory_start();
    s_print = esp_log_set_vprintf(print_and_keep);
    log_reset_reason();
}
