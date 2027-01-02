#include "logs.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <esp_log.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "logs_all.h"
#include "logs_memory.h"

#define LINE_SIZE 320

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
// say what went wrong.
static const char* const IGNORED_TAGS[] = {
    "esp-tls",
    "esp-tls-mbedtls",
    "transport_base",
    "HTTP_CLIENT",
    "Dynamic Impl",
};

static vprintf_like_t s_print; // writes to the serial port
static SemaphoreHandle_t s_lock;
static char s_line[LINE_SIZE]; // the line so far, without its end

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
 * @brief Check if the Logs tab should have this line.
 *
 * @param[in] level The level of the line
 * @param[in] tag The name in the line, like "sync_file"
 * @param[in] part The first word of that name, like "sync"
 */
static bool should_keep(logs_level_t level, const char* tag, const char* part)
{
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
 * @brief Check if a text is the start of a line, like "W (1234) ".
 */
static bool is_line_start(const char* text)
{
    logs_level_t level;
    return get_level(text[0], &level) && text[1] == ' ' && text[2] == '(';
}

/**
 * @brief Keep a line that looks like "W (1234) sync_file: the text".
 *
 * @param[in] line The line. This function changes it
 */
static void keep_line(char* line)
{
    // The lines of the web server can have a key in them.
    if (strstr(line, ") httpd") != NULL)
    {
        return;
    }

    line[strcspn(line, "\r\n")] = '\0';
    logs_all_add(line);
    logs_all_add("\n");

    logs_level_t level;
    char* tag = strstr(line, ") ");
    if (!is_line_start(line) || !get_level(line[0], &level) || tag == NULL)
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

    // "sync_file" and "sync_move" are both the part "sync".
    char part[LOGS_PART_SIZE];
    snprintf(part, sizeof(part), "%.*s", (int)strcspn(tag, "_"), tag);

    if (text[0] != '\0' && should_keep(level, tag, part))
    {
        logs_memory_add(level, part, text);
    }
}

/**
 * @brief Add a piece of text to the line, and keep the line when it is complete.
 *
 * Most lines come in one piece. The Wi-Fi of ESP-IDF writes the start, the text and the end of a
 * line separately.
 */
static void add_piece(const char* format, va_list arguments)
{
    static char s_piece[LINE_SIZE];
    vsnprintf(s_piece, sizeof(s_piece), format, arguments);

    // Another task can write a line before this one has its end.
    if (is_line_start(s_piece) && s_line[0] != '\0')
    {
        keep_line(s_line);
        s_line[0] = '\0';
    }

    strlcat(s_line, s_piece, sizeof(s_line));
    if (strchr(s_piece, '\n') != NULL || strlen(s_line) == sizeof(s_line) - 1)
    {
        keep_line(s_line);
        s_line[0] = '\0';
    }
}

/**
 * @brief Print a piece of the log, and keep it. ESP-IDF calls this for everything it logs.
 */
static int print_and_keep(const char* format, va_list arguments)
{
    va_list copy;
    va_copy(copy, arguments);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    add_piece(format, copy);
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
