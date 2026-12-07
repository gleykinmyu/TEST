#pragma once

#include <cstddef>

namespace panel {

using ModbusEnabledChangedHook = void (*)(size_t button_index);

void modbus_register_set_enabled_hook(ModbusEnabledChangedHook hook);

} // namespace panel