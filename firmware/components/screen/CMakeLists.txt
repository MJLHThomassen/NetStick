if(CONFIG_NETSTICK_SCREEN)
    set(SCREEN_SRCS
        "screen.c"
        "screen_canvas.c"
        "screen_file_type.c"
        "screen_files.c"
        "screen_firmware.c"
        "screen_icon.c"
        "screen_letters.c"
        "screen_mask.c"
        "screen_message.c"
        "screen_message_update.c"
        "screen_page.c"
        "screen_page_about.c"
        "screen_page_file.c"
        "screen_page_links.c"
        "screen_page_problem.c"
        "screen_page_server.c"
        "screen_page_space.c"
        "screen_page_wifi.c"
        "screen_panel.c"
        "screen_qr.c"
        "screen_setup.c"
        "screen_signal.c"
        "screen_state.c"
        "screen_text.c"
        "screen_text_block.c"
        "screen_turns.c"
    )
    set(SCREEN_FILES
        "assets/fonts.bin"
        "assets/icons.bin"
    )
else()
    set(SCREEN_SRCS "screen_none.c")
    set(SCREEN_FILES)
endif()

idf_component_register(
    SRCS
        "screen_settings.c"
        "screen_settings_json.c"
        ${SCREEN_SRCS}

    INCLUDE_DIRS
        "include"

    REQUIRES
        cjson

    PRIV_REQUIRES
        esp_driver_gpio
        esp_driver_spi
        esp_lcd
        esp_rom
        esp_timer
        firmware_update
        network
        qrcode
        settings
        storage
        sync
        usb_drive

    EMBED_FILES
        ${SCREEN_FILES}
)
