idf_component_register(
    SRCS
        "server_client.c"
        "server_client_clock.c"
        "server_client_connection.c"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        cjson
        esp_http_client
        esp_timer
        mbedtls
        settings
)
