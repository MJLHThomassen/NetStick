idf_component_register(
    SRCS
        "logs.c"
        "logs_all.c"
        "logs_memory.c"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        esp_system
        esp_timer
        log
)
