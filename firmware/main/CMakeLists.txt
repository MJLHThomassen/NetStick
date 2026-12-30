if(CONFIG_NETSTICK_BOARD_QEMU)
    set(net "qemu.c")
else()
    set(net "net_wifi.c")
endif()

idf_component_register(
    SRCS "main.c" "settings.c" "storage.c" "flash_disk.c" "led.c" "client.c" "sync.c" "web.c" ${net}
    INCLUDE_DIRS "."
    EMBED_TXTFILES "web/index.html")
