# ESP-IDF project root
cmake_minimum_required(VERSION 3.16)

option(BSP_STUB "Use BSP display stub instead of Waveshare RGB LCD hardware" OFF)

if(DEFINED APP_DISPLAY_DIAG)
    add_compile_definitions(APP_DISPLAY_DIAG=${APP_DISPLAY_DIAG})
endif()
if(DEFINED APP_LATENCY_DIAG)
    add_compile_definitions(APP_LATENCY_DIAG=${APP_LATENCY_DIAG})
endif()
if(DEFINED APP_MODBUS_UART_EVENT)
    add_compile_definitions(APP_MODBUS_UART_EVENT=${APP_MODBUS_UART_EVENT})
endif()
if(DEFINED APP_LVGL_NOTIFY_SYNC)
    add_compile_definitions(APP_LVGL_NOTIFY_SYNC=${APP_LVGL_NOTIFY_SYNC})
endif()
if(DEFINED APP_LCD_PCLK_HZ)
    add_compile_definitions(APP_LCD_PCLK_HZ=${APP_LCD_PCLK_HZ})
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
add_compile_options("-Wno-attributes")
project(lvgl_wirenboard_panel)