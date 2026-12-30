idf_component_register(
    SRCS "main.c" "settings.c" "storage.c" "flash_disk.c" "usb.c" "led.c" "client.c" "sync.c" "web.c" "net_wifi.c"
    INCLUDE_DIRS "."
    EMBED_TXTFILES "web/index.html")
