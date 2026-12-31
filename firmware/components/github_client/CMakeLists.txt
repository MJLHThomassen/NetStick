idf_component_register(
    SRCS
        "github_client.c"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        esp_http_client
        mbedtls
)
