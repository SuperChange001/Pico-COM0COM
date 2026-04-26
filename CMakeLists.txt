# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico CACHE STRING "Board type")
set(COM0COM_CDC_COUNT "" CACHE STRING "Optional CDC port count override: 2 or 4")
set(COM0COM_ROUTE_CDC0 "" CACHE STRING "Optional route target for CDC0")
set(COM0COM_ROUTE_CDC1 "" CACHE STRING "Optional route target for CDC1")
set(COM0COM_ROUTE_CDC2 "" CACHE STRING "Optional route target for CDC2")
set(COM0COM_ROUTE_CDC3 "" CACHE STRING "Optional route target for CDC3")
set(COM0COM_USB_VID "" CACHE STRING "Optional USB vendor ID override")
set(COM0COM_USB_PID "" CACHE STRING "Optional USB product ID override")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(pico_com0com C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1

if (TARGET tinyusb_device)
    add_executable(pico_com0com
            pico_com0com.c
            usb_descriptors.c
            )

    # pull in common dependencies
    target_include_directories(pico_com0com PRIVATE ${CMAKE_CURRENT_LIST_DIR})
    target_link_libraries(pico_com0com
            pico_stdlib
            pico_unique_id
            tinyusb_device
            tinyusb_board
            )

    foreach(option
            COM0COM_CDC_COUNT
            COM0COM_ROUTE_CDC0
            COM0COM_ROUTE_CDC1
            COM0COM_ROUTE_CDC2
            COM0COM_ROUTE_CDC3
            COM0COM_USB_VID
            COM0COM_USB_PID)
        if (NOT "${${option}}" STREQUAL "")
            target_compile_definitions(pico_com0com PRIVATE ${option}=${${option}})
        endif()
    endforeach()

    # USB is managed directly by TinyUSB for the composite CDC device.
    pico_enable_stdio_usb(pico_com0com 0)
    pico_enable_stdio_uart(pico_com0com 0)

    # create map/bin/hex/uf2 file etc.
    pico_add_extra_outputs(pico_com0com)

    # add url via pico_set_program_url
elseif(PICO_ON_DEVICE)
    message("Skipping pico_com0com because TinyUSB submodule is not initialized in the SDK")
endif()
