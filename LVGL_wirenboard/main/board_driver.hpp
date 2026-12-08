#pragma once

#include "driver/uart.h"
#include "esp_err.h"

#include "freertos/FreeRTOS.h"

namespace board {

esp_err_t uart_rs485_init();
int uart_read(uint8_t* buf, int max_len, int timeout_ms);
int uart_write(const uint8_t* buf, int len);

/// Drain UART1 event queue; bump RS-485 diagnostic hardware counters when diag enabled.
void uart_consume_events();

#if defined(APP_MODBUS_UART_EVENT) && APP_MODBUS_UART_EVENT
bool uart_wait_event(uart_event_t* ev, TickType_t wait);
void uart_drain_hw_errors(const uart_event_t& ev);
int uart_read_available(uint8_t* buf, int max_len);
size_t uart_rx_buffered_len();
void uart_configure_rx_tuning();
void uart_flush_rx();
void uart_read_event_chunk(uint8_t* buf, size_t want, size_t* out_read);
void uart_event_recover_rx();
void uart_event_init_rx();
#endif

esp_err_t display_init();

/// Poll GT911 touch read (diag task only).
void touch_diag_poll();

} // namespace board