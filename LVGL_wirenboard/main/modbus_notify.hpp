#pragma once

#include <cstddef>
#include <cstdint>

#if defined(APP_MODBUS_ESP_MODBUS_WB) && APP_MODBUS_ESP_MODBUS_WB
#include "modbus_esp_wb_slave.hpp"
namespace modbus_notify {
inline void notify_button_press(const size_t index, const uint16_t counter) {
    modbus_esp_wb_slave::notify_button_press(index, counter);
}
inline void notify_discrete_input(const size_t index) {
    modbus_esp_wb_slave::notify_discrete_input(index);
}
} // namespace modbus_notify
#else
#include "modbus_uart_task.hpp"
namespace modbus_notify {
inline void notify_button_press(const size_t index, const uint16_t counter) {
    modbus_task::notify_button_press(index, counter);
}
inline void notify_discrete_input(const size_t index) {
    modbus_task::notify_discrete_input(index);
}
} // namespace modbus_notify
#endif