cmake_minimum_required(VERSION 3.16)
project(panel_shared LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(panel_core
    src/button_model.cpp
    src/utf8_label.cpp
    src/modbus_rtu.cpp
    src/modbus_register_server.cpp
    src/fast_modbus.cpp
    src/wb_master_activity.cpp
)
target_include_directories(panel_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_definitions(panel_core PRIVATE WB_MASTER_ACTIVITY_TEST=1)

enable_testing()

add_executable(panel_tests
    tests/test_main.cpp
    tests/test_button_model.cpp
    tests/test_utf8_label.cpp
    tests/test_modbus_rtu.cpp
    tests/test_modbus_server.cpp
    tests/test_modbus_discrete.cpp
    tests/test_fast_modbus.cpp
    tests/test_wb_master_activity.cpp
    tests/test_modbus_label_partial.cpp
)
target_link_libraries(panel_tests PRIVATE panel_core)
target_compile_definitions(panel_tests PRIVATE WB_MASTER_ACTIVITY_TEST=1)

include(CTest)
add_test(NAME panel_tests COMMAND panel_tests)