cmake_minimum_required(VERSION 3.16)
set(PROJECT_VER "0.9.0")
option(FIREBIRD_USB_MSC "Experimental USB mass storage (UART-only console)" OFF)
if(FIREBIRD_USB_MSC)
    set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/optional/log_usb_msc")
endif()
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(firebird_gateway)

