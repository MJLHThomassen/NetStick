idf_component_register(
    SRCS
        "info_file.c"
        "info_file_text.c"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        drive
        esp_app_format
        esp_hw_support
        network
        settings
        storage
        usb_drive
)
