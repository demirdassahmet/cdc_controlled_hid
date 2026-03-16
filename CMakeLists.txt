cmake_minimum_required(VERSION 3.13)

# Pull in SDK (must be before project())
include(${CMAKE_CURRENT_LIST_DIR}/pico_sdk_import.cmake)

project(usb_hid_cdc C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(usb_hid_cdc
    ${CMAKE_CURRENT_LIST_DIR}/src/main.c
    ${CMAKE_CURRENT_LIST_DIR}/src/usb_descriptors.c
)

target_include_directories(usb_hid_cdc PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/src
)

target_link_libraries(usb_hid_cdc
    pico_stdlib
    tinyusb_device
    tinyusb_board
)

# Disable default UART/USB stdio — we handle USB ourselves
pico_enable_stdio_usb(usb_hid_cdc 0)
pico_enable_stdio_uart(usb_hid_cdc 0)

pico_add_extra_outputs(usb_hid_cdc)
