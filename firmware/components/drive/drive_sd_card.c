#include "drive_sd_card.h"

#include <driver/sdmmc_host.h>
#include <esp_log.h>
#include <sdkconfig.h>
#include <sdmmc_cmd.h>

static const char* TAG = "drive_sd_card";

static sdmmc_card_t s_card;

/**
 * @brief Fill in which pins are connected to the SD card slot.
 */
static sdmmc_slot_config_t get_slot_config(void)
{
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.clk = CONFIG_NETSTICK_SD_CLK;
    slot.cmd = CONFIG_NETSTICK_SD_CMD;
    slot.d0 = CONFIG_NETSTICK_SD_D0;
    slot.width = 1; // number of data pins

#if CONFIG_NETSTICK_SD_4BIT
    slot.d1 = CONFIG_NETSTICK_SD_D1;
    slot.d2 = CONFIG_NETSTICK_SD_D2;
    slot.d3 = CONFIG_NETSTICK_SD_D3;
    slot.width = 4;
#endif

    return slot;
}

bool drive_sd_card_open(void)
{
    sdmmc_slot_config_t slot = get_slot_config();
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();

#if !CONFIG_NETSTICK_SD_4BIT
    host.flags = SDMMC_HOST_FLAG_1BIT;
#endif

    if (sdmmc_host_init() != ESP_OK)
    {
        return false;
    }

    esp_err_t result = sdmmc_host_init_slot(host.slot, &slot);
    if (result == ESP_OK)
    {
        result = sdmmc_card_init(&host, &s_card);
    }

    if (result != ESP_OK)
    {
        ESP_LOGW(TAG, "no SD card: %s", esp_err_to_name(result));
        sdmmc_host_deinit();
        return false;
    }

    return true;
}

uint32_t drive_sd_card_get_sector_count(void)
{
    return s_card.csd.capacity;
}

uint32_t drive_sd_card_get_sector_size(void)
{
    return s_card.csd.sector_size;
}

bool drive_sd_card_read(uint32_t first_sector, uint32_t count, void* data)
{
    return sdmmc_read_sectors(&s_card, data, first_sector, count) == ESP_OK;
}

bool drive_sd_card_write(uint32_t first_sector, uint32_t count, const void* data)
{
    return sdmmc_write_sectors(&s_card, data, first_sector, count) == ESP_OK;
}
