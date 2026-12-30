#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "ff.h"

#define FLASH_SECTOR 512

/**
 * Open the "storage" partition as a disk with sectors of 512 bytes.
 * @param pdrv FatFs drive number
 * @return Number of sectors, or 0 if it doesn't work
 */
uint32_t flash_disk_open(BYTE pdrv);

bool flash_disk_read(uint32_t sector, uint32_t count, uint8_t *data);

/** Write sectors. The last ones can stay in memory until flash_disk_flush(). */
bool flash_disk_write(uint32_t sector, uint32_t count, const uint8_t *data);

bool flash_disk_flush(void);
