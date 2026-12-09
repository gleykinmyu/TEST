set(SHARED_DIR ${CMAKE_CURRENT_LIST_DIR}/../../shared)

idf_component_register(
    SRCS
        ${SHARED_DIR}/src/utf8_label.cpp
        ${SHARED_DIR}/src/registers.cpp
        ${SHARED_DIR}/src/modbus_rules.cpp
        ${SHARED_DIR}/src/wb_master_activity.cpp
    INCLUDE_DIRS
        ${SHARED_DIR}/include
    REQUIRES
)