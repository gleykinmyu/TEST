#pragma once

#include <driver/uart.h>

namespace app_config {

inline constexpr uint8_t kModbusSlaveId = 17;

#ifndef APP_RS485_BAUD
#define APP_RS485_BAUD 115200
#endif
inline constexpr uint32_t kUartBaud = APP_RS485_BAUD;

inline constexpr uint32_t kModbusT35Us(uint32_t baud) {
    return (38500000u + baud - 1u) / baud;
}

inline constexpr uart_word_length_t kUartDataBits = UART_DATA_8_BITS;
inline constexpr uart_parity_t kUartParity = UART_PARITY_DISABLE;
inline constexpr uart_stop_bits_t kUartStopBits = UART_STOP_BITS_2;

inline constexpr int kLvglSyncIntervalMs = 300;
inline constexpr int kCommBarHeight = 30;
inline constexpr int kWbCommTimeoutMs = 3000;

} // namespace app_config