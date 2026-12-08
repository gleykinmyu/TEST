if(BSP_STUB)
    set(BSP_DISPLAY_DEPS bsp_display_stub esp_lvgl_port)
else()
    set(BSP_DISPLAY_DEPS waveshare_rgb_lcd_port)
endif()

set(MAIN_SRCS
    app_main.cpp
    board_driver.cpp
    lvgl_button_view.cpp
    lvgl_comm_indicator.cpp
    status_line.cpp
    modbus_esp_slave.cpp
    ui_trace.cpp
    ui_debug_overlay.cpp
    display_diag.cpp
    ui_sync_notify.cpp
)

set(MAIN_REQUIRES
    panel_shared
    panel_font
    ${BSP_DISPLAY_DEPS}
    driver
    freertos
    lvgl
    esp_lcd
    framebuffer_trace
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

if(BSP_STUB)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE BSP_STUB=1)
endif()

if(DEFINED APP_DISPLAY_DIAG)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_DISPLAY_DIAG=${APP_DISPLAY_DIAG})
endif()
if(DEFINED APP_LCD_PCLK_HZ)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_LCD_PCLK_HZ=${APP_LCD_PCLK_HZ})
endif()