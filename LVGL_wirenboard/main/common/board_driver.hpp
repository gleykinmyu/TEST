#pragma once

#include "driver/uart.h"
#include "esp_err.h"

namespace board {

inline constexpr int kDisplayWidth = 800;
inline constexpr int kDisplayHeight = 480;
inline constexpr uart_port_t kRs485Uart = UART_NUM_1;
inline constexpr int kRs485TxGpio = 16;
inline constexpr int kRs485RxGpio = 15;

esp_err_t display_init();

} // namespace board