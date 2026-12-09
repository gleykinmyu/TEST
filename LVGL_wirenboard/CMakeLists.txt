# ESP-IDF project root
cmake_minimum_required(VERSION 3.16)

if(DEFINED APP_LCD_PCLK_HZ)
    add_compile_definitions(APP_LCD_PCLK_HZ=${APP_LCD_PCLK_HZ})
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
add_compile_options("-Wno-attributes")
project(lvgl_wirenboard_panel)