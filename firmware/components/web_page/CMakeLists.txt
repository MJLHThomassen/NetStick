idf_component_register(
    SRCS
        "web_page.c"
        "web_page_json.c"
        "web_page_pairing.c"
        "web_page_setup.c"
        "web_page_status.c"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        cjson
        drive
        esp_app_format
        esp_http_server
        esp_timer
        network
        settings
        storage
        sync
        usb_drive

    EMBED_TXTFILES
        "index.html"
)
