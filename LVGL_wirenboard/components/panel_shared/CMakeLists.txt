set(SHARED_DIR ${CMAKE_CURRENT_LIST_DIR}/../../shared)

idf_component_register(
    SRCS
        ${SHARED_DIR}/src/button_model.cpp
        ${SHARED_DIR}/src/utf8_label.cpp
        ${SHARED_DIR}/src/modbus_rtu.cpp
        ${SHARED_DIR}/src/modbus_register_server.cpp
        ${SHARED_DIR}/src/fast_modbus.cpp
        ${SHARED_DIR}/src/wb_master_activity.cpp
    INCLUDE_DIRS
        ${SHARED_DIR}/include
    REQUIRES
)

if(DEFINED APP_LATENCY_DIAG)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_LATENCY_DIAG=${APP_LATENCY_DIAG})
endif()
if(DEFINED APP_LVGL_NOTIFY_SYNC)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_LVGL_NOTIFY_SYNC=${APP_LVGL_NOTIFY_SYNC})
endif()