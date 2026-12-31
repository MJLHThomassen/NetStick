idf_component_register(
    SRCS
        "firmware_update.c"
        "firmware_update_image.c"
        "firmware_update_signature.c"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        app_update
        esp_app_format
        esp_partition
        esp_timer
        mbedtls
        network
        settings
        storage
        usb_drive
)
