#pragma once

#include "modbus_map.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace panel {

/// One byte per holding register, low byte only (wb-mqtt-serial string channel).
struct LabelRegs {
    std::array<uint16_t, kLabelRegCount> data{};
};

enum class LabelApplyResult {
    Ok,
    InvalidUtf8,
};

/// Validate UTF-8 (no overlong, no surrogate). Does not require NUL terminator in buffer.
bool utf8_valid(const uint8_t* data, size_t len);

/// Pack up to 32 UTF-8 bytes; shorter labels zero-pad remainder.
LabelRegs label_pack(const std::string& text);

/// Decode label: read stops at 0x00 or 0xFF (Wiren Board string read semantics).
std::string label_unpack(const LabelRegs& regs);

/// Apply `new_bytes` (exactly 32 bytes from FC16) after UTF-8 validation.
LabelApplyResult label_apply_raw(std::string& current, const uint8_t new_bytes[kLabelByteLen]);

/// Modbus FC16 partial overlap helpers for tests.
std::vector<uint16_t> label_bytes_to_regs(const uint8_t* bytes, size_t len);
void label_regs_to_bytes(const uint16_t* regs, size_t reg_count, uint8_t* out, size_t out_len);

} // namespace panel