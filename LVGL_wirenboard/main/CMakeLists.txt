if(BSP_STUB)
    set(BSP_DISPLAY_DEPS bsp_display_stub esp_lvgl_port)
else()
    set(BSP_DISPLAY_DEPS waveshare_rgb_lcd_port)
endif()

idf_component_register(
    SRCS
        app_main.cpp
        board_driver.cpp
        lvgl_button_view.cpp
        lvgl_comm_indicator.cpp
        status_line.cpp
        modbus_uart_task.cpp
        rs485_diag.cpp
        ui_trace.cpp
        ui_debug_overlay.cpp
        display_diag.cpp
        latency_diag.cpp
        ui_sync_notify.cpp
    INCLUDE_DIRS
        .
    REQUIRES
        panel_shared
        panel_font
        ${BSP_DISPLAY_DEPS}
        driver
        freertos
        lvgl
        esp_lcd
        framebuffer_trace
)

if(BSP_STUB)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE BSP_STUB=1)
endif()

if(DEFINED APP_DISPLAY_DIAG)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_DISPLAY_DIAG=${APP_DISPLAY_DIAG})
endif()
if(DEFINED APP_LATENCY_DIAG)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_LATENCY_DIAG=${APP_LATENCY_DIAG})
endif()
if(DEFINED APP_MODBUS_UART_EVENT)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_MODBUS_UART_EVENT=${APP_MODBUS_UART_EVENT})
endif()
if(DEFINED APP_MODBUS_UART_FAST_POLL)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_MODBUS_UART_FAST_POLL=${APP_MODBUS_UART_FAST_POLL})
endif()
if(DEFINED APP_LVGL_NOTIFY_SYNC)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_LVGL_NOTIFY_SYNC=${APP_LVGL_NOTIFY_SYNC})
endif()
if(DEFINED APP_LCD_PCLK_HZ)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_LCD_PCLK_HZ=${APP_LCD_PCLK_HZ})
endif()