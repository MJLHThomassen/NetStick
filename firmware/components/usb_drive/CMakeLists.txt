idf_component_register(
    SRCS
        "usb_drive.c"
        "usb_drive_activity.c"
        "usb_drive_descriptors.c"
        "usb_drive_requests.c"

    INCLUDE_DIRS
        "include"

    PRIV_INCLUDE_DIRS
        "."

    PRIV_REQUIRES
        drive
        esp_hw_support
        esp_timer
        tinyusb

    # Only TinyUSB calls the functions in usb_drive_requests.c and usb_drive_descriptors.c. Without
    # this, the linker thinks that nobody uses them and leaves them out.
    WHOLE_ARCHIVE
)
