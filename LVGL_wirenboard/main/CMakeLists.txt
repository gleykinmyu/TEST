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
    modbus_uart_task.cpp
    rs485_diag.cpp
    ui_trace.cpp
    ui_debug_overlay.cpp
    display_diag.cpp
    latency_diag.cpp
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
)

if(DEFINED APP_MODBUS_ESP_MODBUS AND NOT APP_MODBUS_ESP_MODBUS EQUAL 0)
    if(DEFINED APP_MODBUS_ESP_MODBUS_WB AND NOT APP_MODBUS_ESP_MODBUS_WB EQUAL 0)
        list(APPEND MAIN_SRCS modbus_esp_wb_slave.cpp)
    else()
        list(APPEND MAIN_SRCS modbus_esp_slave.cpp)
    endif()
    if(DEFINED APP_MODBUS_ESP_MODBUS_WB AND NOT APP_MODBUS_ESP_MODBUS_WB EQUAL 0)
        list(APPEND MAIN_REQUIRES esp-modbus-wb)
    else()
        list(APPEND MAIN_REQUIRES latency_f_espmodbus)
    endif()
endif()

idf_component_register(
    SRCS
        ${MAIN_SRCS}
    INCLUDE_DIRS
        .
    REQUIRES
        ${MAIN_REQUIRES}
)

if(DEFINED APP_MODBUS_ESP_MODBUS_WB AND NOT APP_MODBUS_ESP_MODBUS_WB EQUAL 0)
    idf_build_get_property(main_build_components BUILD_COMPONENTS)
    if("espressif__esp-modbus" IN_LIST main_build_components)
        message(FATAL_ERROR "main: espressif__esp-modbus must not be built with esp-modbus-wb (check EXCLUDE_COMPONENTS)")
    endif()
endif()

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
if(DEFINED APP_MODBUS_ESP_MODBUS AND NOT APP_MODBUS_ESP_MODBUS EQUAL 0)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_MODBUS_ESP_MODBUS=${APP_MODBUS_ESP_MODBUS})
endif()
if(DEFINED APP_MODBUS_ESP_MODBUS_WB AND NOT APP_MODBUS_ESP_MODBUS_WB EQUAL 0)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_MODBUS_ESP_MODBUS_WB=${APP_MODBUS_ESP_MODBUS_WB})
endif()