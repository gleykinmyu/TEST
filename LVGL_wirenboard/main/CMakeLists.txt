set(MAIN_SRCS
    app_main.cpp
    board_driver.cpp
    lvgl_comm_indicator.cpp
    modbus_device.cpp
    widgets/button.cpp
)

set(MAIN_REQUIRES
    panel_shared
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
        ${MAIN_SRCS}
    INCLUDE_DIRS
        .
    REQUIRES
        ${MAIN_REQUIRES}
)

if(DEFINED APP_LCD_PCLK_HZ)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_LCD_PCLK_HZ=${APP_LCD_PCLK_HZ})
endif()