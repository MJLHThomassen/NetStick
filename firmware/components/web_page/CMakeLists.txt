idf_component_register(
    SRCS
        "web_page.c"
        "web_page_access.c"
        "web_page_alone.c"
        "web_page_assets.c"
        "web_page_change.c"
        "web_page_code.c"
        "web_page_drive.c"
        "web_page_file.c"
        "web_page_firmware.c"
        "web_page_hostname.c"
        "web_page_json.c"
        "web_page_list.c"
        "web_page_logs.c"
        "web_page_logs_live.c"
        "web_page_media.c"
        "web_page_pairing.c"
        "web_page_range.c"
        "web_page_restart.c"
        "web_page_screen.c"
        "web_page_send.c"
        "web_page_setup.c"
        "web_page_status.c"
        "web_page_url.c"
        "web_page_version.c"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        cjson
        drive
        esp_app_format
        esp_http_server
        esp_hw_support
        esp_timer
        firmware_update
        logs
        network
        screen
        settings
        storage
        sync
        usb_drive

    EMBED_FILES
        "page/fonts/barlow-condensed-bold.woff2"
        "page/fonts/barlow-regular.woff2"
        "page/fonts/barlow-semibold.woff2"
)

# ---- Make the page smaller, and put it in the firmware

if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    include(esbuild.cmake)

    file(GLOB PAGE_FILES CONFIGURE_DEPENDS page/*.html page/*.css page/*.js)
    set(PAGE_FOLDER ${CMAKE_CURRENT_BINARY_DIR}/page)
    set(CHANGELOG ${COMPONENT_DIR}/../../CHANGELOG.md)
    set(SMALL_FILES
        ${PAGE_FOLDER}/index.html.gz
        ${PAGE_FOLDER}/style.css.gz
        ${PAGE_FOLDER}/app.js.gz
        ${PAGE_FOLDER}/changelog.md.gz
    )
    idf_build_get_property(python PYTHON)

    add_custom_command(
        OUTPUT ${SMALL_FILES}
        COMMAND
            ${python} ${COMPONENT_DIR}/make_page.py
            ${ESBUILD} ${COMPONENT_DIR}/page ${CHANGELOG} ${PAGE_FOLDER}
        DEPENDS make_page.py ${PAGE_FILES} ${CHANGELOG}
        VERBATIM
    )
    add_custom_target(web_page_files DEPENDS ${SMALL_FILES})

    foreach(SMALL_FILE ${SMALL_FILES})
        target_add_binary_data(${COMPONENT_LIB} ${SMALL_FILE} BINARY DEPENDS web_page_files)
    endforeach()
endif()
