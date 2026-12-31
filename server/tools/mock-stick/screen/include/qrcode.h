#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

typedef const uint8_t* esp_qrcode_handle_t;

typedef struct esp_qrcode_config_s
{
    void (*display_func)(esp_qrcode_handle_t code);
    int max_qrcode_version;
    int qrcode_ecc_level;
} esp_qrcode_config_t;

#define ESP_QRCODE_ECC_LOW 0

esp_err_t esp_qrcode_generate(esp_qrcode_config_t* config, const char* text);
int esp_qrcode_get_size(esp_qrcode_handle_t code);
bool esp_qrcode_get_module(esp_qrcode_handle_t code, int x, int y);
