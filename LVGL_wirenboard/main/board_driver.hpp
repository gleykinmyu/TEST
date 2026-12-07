#pragma once

#include "esp_err.h"

namespace board {

esp_err_t uart_rs485_init();
int uart_read(uint8_t* buf, int max_len, int timeout_ms);
int uart_write(const uint8_t* buf, int len);

/// Drain UART1 event queue; bump RS-485 diagnostic hardware counters when diag enabled.
void uart_consume_events();

esp_err_t display_init();

/// Poll GT911 touch read (diag task only).
void touch_diag_poll();

} // namespace board