idf_component_register(
    SRCS
        "main.c"

    PRIV_REQUIRES
        button
        esp_app_format
        network
        screen
        settings
        status_light
        storage
        sync
        web_page
)
