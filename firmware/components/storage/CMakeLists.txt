idf_component_register(
    SRCS
        "storage.c"
        "storage_fat.c"
        "storage_fat_missing.c"
        "storage_files.c"
        "storage_list.c"
        "storage_path.c"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        drive
        fatfs
        settings
        usb_drive
        vfs
)
