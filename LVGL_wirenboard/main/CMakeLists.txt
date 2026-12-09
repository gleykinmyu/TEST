if(NOT DEFINED PANEL_EXAMPLE)
    set(PANEL_EXAMPLE example_test)
endif()

set(PANEL_EXAMPLE_DIR ${CMAKE_CURRENT_LIST_DIR}/${PANEL_EXAMPLE})

if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    if(NOT EXISTS "${PANEL_EXAMPLE_DIR}/app_main.cpp")
        message(FATAL_ERROR "PANEL_EXAMPLE '${PANEL_EXAMPLE}' has no app_main.cpp")
    endif()
endif()

set(COMMON_SRCS
    common/board_driver.cpp
    common/mb/modbus.cpp
    common/mb/esp_mb_callbacks.cpp
    common/mb/register_access.cpp
    common/mb/reg_lock.cpp
    common/mb/mb_areas.cpp
    common/mb/utf8_label.cpp
    common/mb/wb_master_activity.cpp
    common/ui/button/button.cpp
    common/ui/label/label.cpp
    common/ui/led/led.cpp
    common/ui/lvgl_comm_indicator.cpp
    common/ui/ui_task.cpp
)

# ESP-IDF also evaluates this file in script mode, where CONFIGURE_DEPENDS is rejected.
if(CMAKE_SCRIPT_MODE_FILE)
    file(GLOB_RECURSE EXAMPLE_SRCS "${PANEL_EXAMPLE_DIR}/*.cpp")
else()
    file(GLOB_RECURSE EXAMPLE_SRCS CONFIGURE_DEPENDS "${PANEL_EXAMPLE_DIR}/*.cpp")
endif()

set(MAIN_REQUIRES
    panel_font
    waveshare_rgb_lcd_port
    driver
    freertos
    lvgl
    esp_lcd
    espressif__esp-modbus
)

idf_component_register(
    SRCS
        ${COMMON_SRCS}
        ${EXAMPLE_SRCS}
    INCLUDE_DIRS
        common
        ${PANEL_EXAMPLE_DIR}
        ${PANEL_EXAMPLE_DIR}/mb
        ${PANEL_EXAMPLE_DIR}/ui
    REQUIRES
        ${MAIN_REQUIRES}
)

if(DEFINED APP_LCD_PCLK_HZ)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_LCD_PCLK_HZ=${APP_LCD_PCLK_HZ})
endif()