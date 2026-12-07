#pragma once

#include <cstddef>
#include <cstdint>

struct ModbusServerDiag {
    void (*fc16_label)(size_t btn, uint16_t start, uint16_t qty, uint8_t byte_count,
                       const uint8_t* payload, size_t payload_len, int utf8_result,
                       bool model_applied, uint8_t tail_cleared_from);
    void (*fc02_read)(uint16_t start, uint16_t qty, uint8_t pressed_enabled_mask6,
                      uint8_t resp_first_byte);
    void (*fc06_enabled)(size_t btn, uint16_t value, bool pressed_was, bool pressed_now);
};

void modbus_register_server_set_diag(ModbusServerDiag* d);