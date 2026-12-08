#pragma once

#include "button_model.h"

namespace modbus_esp_wb_slave {

void start(panel::ButtonModel& model);

void notify_button_press(size_t index, uint16_t counter);
void notify_discrete_input(size_t index);

} // namespace modbus_esp_wb_slave