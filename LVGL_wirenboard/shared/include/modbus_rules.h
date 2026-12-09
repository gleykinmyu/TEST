#pragma once

#include "modbus_map.h"

#include <cstddef>
#include <cstdint>

namespace panel {

/// FC16 label rewrite needs 6 + 32*2 bytes in the PDU buffer.
inline constexpr uint16_t kLabelWritePduLen = 70;

/// @return 0 = forward to standard handler; else Modbus exception code.
uint8_t check_read_regs(const uint8_t* pdu, uint16_t len);

/// FC02 discrete inputs.
uint8_t check_read_discrete(const uint8_t* pdu, uint16_t len);

/// FC06 — buffer must be len >= 5. Normalizes enabled values in place when returning 0.
uint8_t prepare_write_single(uint8_t* pdu, uint16_t len, uint16_t& original_value);

void restore_write_single(uint8_t* pdu, uint16_t original_value);

/// FC16 label write — pdu capacity must be >= kLabelWritePduLen.
uint8_t prepare_write_label(uint8_t* pdu, uint16_t& len, uint16_t& original_qty);

void restore_write_multi_qty(uint8_t* pdu, uint16_t original_qty);

/// Per-property dirty bits (`modbus_map.h`) for a holding register write range.
uint32_t holding_dirty_bits(uint16_t offset, size_t count);

} // namespace panel