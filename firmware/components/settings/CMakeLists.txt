idf_component_register(
    SRCS
        "settings.c"
        "settings_cipher.c"
        "settings_flashed.c"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        cjson
        efuse
        esp_hw_support
        esp_partition
        esp_security
        mbedtls
        nvs_flash
)
