cmake_minimum_required(VERSION 3.16)
set(PROJECT_VER "0.19.0")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(netstick)

# TinyUSB needs our tusb_config.h, which is in components/usb_drive.
idf_build_get_property(components BUILD_COMPONENTS)
if(tinyusb IN_LIST components)
    idf_component_get_property(tinyusb tinyusb COMPONENT_LIB)
else()
    idf_component_get_property(tinyusb espressif__tinyusb COMPONENT_LIB)
endif()
target_include_directories(${tinyusb} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/components/usb_drive")
