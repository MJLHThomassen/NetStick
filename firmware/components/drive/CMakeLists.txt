set(SD_CARD_SRCS)

if(CONFIG_NETSTICK_SD)
    list(APPEND SD_CARD_SRCS "drive_sd_card.c")
endif()

idf_component_register(
    SRCS
        "drive.c"
        "drive_flash.c"
        "drive_flash_journal.c"
        "drive_flash_pages.c"
        ${SD_CARD_SRCS}

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        esp_driver_sdmmc
        esp_partition
        esp_rom
        sdmmc
        wear_levelling
)
