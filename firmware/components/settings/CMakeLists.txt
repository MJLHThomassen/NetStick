idf_component_register(
    SRCS
        "settings.c"
        "settings_flashed.c"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        cjson
        esp_partition
        nvs_flash
)
