idf_component_register(
    SRCS
        "button.c"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        esp_driver_gpio
        settings
        status_light
        storage
        sync
        web_page
)
