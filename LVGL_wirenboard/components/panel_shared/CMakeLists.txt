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