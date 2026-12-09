cmake_minimum_required(VERSION 3.16)
project(panel_tests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PANEL_COMMON_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../main/common)
set(PANEL_TEST_EXAMPLE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../main/example_test)
set(PANEL_MECH_EXAMPLE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../main/example_mech)

add_library(panel_core
    ${PANEL_COMMON_DIR}/mb/utf8_label.cpp
    ${PANEL_COMMON_DIR}/mb/mb_areas.cpp
    ${PANEL_COMMON_DIR}/mb/wb_master_activity.cpp
    ${PANEL_TEST_EXAMPLE_DIR}/mb/test_model.cpp
    ${PANEL_MECH_EXAMPLE_DIR}/mb/mech_model.cpp
    reg_lock_stub.cpp
)
target_include_directories(panel_core PUBLIC ${PANEL_COMMON_DIR})
target_include_directories(panel_core PRIVATE
    ${PANEL_TEST_EXAMPLE_DIR}/mb
    ${PANEL_MECH_EXAMPLE_DIR}/mb
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_definitions(panel_core PRIVATE
    WB_MASTER_ACTIVITY_TEST=1
    PANEL_REG_LOCK_TEST=1
)
target_compile_options(panel_core PRIVATE -UNDEBUG)

enable_testing()

add_executable(panel_tests
    test_main.cpp
    test_utf8_label.cpp
    test_wb_master_activity.cpp
    test_registers.cpp
    test_modbus_rules.cpp
    test_dirty_mask.cpp
    test_mb_areas.cpp
    test_bank_new.cpp
    test_mech_regs.cpp
)
target_link_libraries(panel_tests PRIVATE panel_core)
target_include_directories(panel_tests PRIVATE
    ${PANEL_TEST_EXAMPLE_DIR}/mb
    ${PANEL_MECH_EXAMPLE_DIR}/mb
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_definitions(panel_tests PRIVATE
    WB_MASTER_ACTIVITY_TEST=1
    PANEL_REG_LOCK_TEST=1
)
target_compile_options(panel_tests PRIVATE -UNDEBUG)

include(CTest)
add_test(NAME panel_tests COMMAND panel_tests)