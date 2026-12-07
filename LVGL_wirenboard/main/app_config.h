#pragma once

#include <driver/uart.h>

/// Single configuration point for panel + Modbus (template defaults).
namespace app_config {

inline constexpr uint8_t kModbusSlaveId = 17;

/// RS-485 line speed (compile-time). Override per env: `build_flags = -DAPP_RS485_BAUD=<rate>`.
/// Supported values: 9600, 38400, 115200 (8N2).
#ifndef APP_RS485_BAUD
#define APP_RS485_BAUD 115200
#endif
inline constexpr uint32_t kUartBaud = APP_RS485_BAUD;

/// Modbus RTU T3.5 (3.5 character times) in µs @ 8N2 (11 bits/char). For docs / WB tuning only.
inline constexpr uint32_t kModbusT35Us(uint32_t baud) {
    return (38500000u + baud - 1u) / baud;
}

inline constexpr uart_word_length_t kUartDataBits = UART_DATA_8_BITS;
inline constexpr uart_parity_t kUartParity = UART_PARITY_DISABLE;
inline constexpr uart_stop_bits_t kUartStopBits = UART_STOP_BITS_2;

/// Modbus ring trace (no on-screen log line; `status_line` buffer only when enabled).
#define APP_RS485_DIAG_ENABLED 0
inline constexpr bool kRs485DiagEnabled = (APP_RS485_DIAG_ENABLED != 0);
/// Min interval between bottom-line trace updates when diag is on (ms).
inline constexpr uint32_t kRs485DiagStatusMinMs = 500;

/// How often lvgl_ui_task refreshes widgets from ButtonModel (ms).
inline constexpr int kLvglSyncIntervalMs = 300;

inline constexpr int kStatusBarHeight = 0;
inline constexpr int kCommBarHeight = 30;
inline constexpr int kWbCommTimeoutMs = 3000;

/// On-board RS-485 (Waveshare 02_RS485_Test sdkconfig: TXD=16, RXD=15; auto DE).
inline constexpr int kUartTxGpio = 16;
inline constexpr int kUartRxGpio = 15;
inline constexpr uart_port_t kUartPort = UART_NUM_1;

inline constexpr uint8_t kFastModbusServerId = kModbusSlaveId;

inline constexpr int kDisplayWidth = 800;
inline constexpr int kDisplayHeight = 480;

} // namespace app_config