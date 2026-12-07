#pragma once

#include "app_config.h"

#include "modbus_diag.h"

#include <cstddef>
#include <cstdint>

namespace rs485_diag {

enum class DiscardReason : uint8_t {
    None = 0,
    CrcFail,
    AccOverflow,
    Incomplete,
    WrongSlave,
    ParseFail,
    NotForUs,
};

void start();
void register_modbus_hooks();

void push_frame(uint32_t tick_ms, uint8_t slave, uint8_t func, uint16_t start_reg, uint16_t quantity,
                uint16_t frame_len, uint16_t flags, uint8_t extra_byte, uint32_t rx_to_tx_us);

void push_discard(DiscardReason reason, uint32_t tick_ms, uint8_t slave, uint8_t func,
                  uint16_t frame_len);

void note_tx_result(uint16_t flags, uint8_t exception_code, uint32_t rx_to_tx_us);

void inc_crc_fail();
void inc_uart_fifo_ovf();
void inc_uart_buffer_full();
void inc_uart_frame_err();
void inc_uart_parity_err();
void inc_acc_overflow();
void inc_lvgl_lock_timeout();
void inc_gt911_read_err();

void note_lvgl_label_applied(size_t button_index);

#if !APP_RS485_DIAG_ENABLED

inline void start() {}
inline void register_modbus_hooks() {}
inline void push_frame(uint32_t, uint8_t, uint8_t, uint16_t, uint16_t, uint16_t, uint16_t, uint8_t,
                       uint32_t) {}
inline void push_discard(DiscardReason, uint32_t, uint8_t, uint8_t, uint16_t) {}
inline void note_tx_result(uint16_t, uint8_t, uint32_t) {}
inline void inc_crc_fail() {}
inline void inc_uart_fifo_ovf() {}
inline void inc_uart_buffer_full() {}
inline void inc_uart_frame_err() {}
inline void inc_uart_parity_err() {}
inline void inc_acc_overflow() {}
inline void inc_lvgl_lock_timeout() {}
inline void inc_gt911_read_err() {}
inline void note_lvgl_label_applied(size_t) {}

#endif

} // namespace rs485_diag