set(LED_SRCS)

if(CONFIG_NETSTICK_LED_WS2812)
    list(APPEND LED_SRCS "status_light_ws2812.c")
elseif(CONFIG_NETSTICK_LED_APA102)
    list(APPEND LED_SRCS "status_light_apa102.c")
else()
    list(APPEND LED_SRCS "status_light_none.c")
endif()

idf_component_register(
    SRCS
        "status_light.c"
        "status_light_color.c"
        ${LED_SRCS}

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        esp_driver_gpio
        firmware_update
        led_strip
        network
        settings
        storage
        sync
)
