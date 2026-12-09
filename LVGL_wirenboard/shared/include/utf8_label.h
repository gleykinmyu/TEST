#pragma once

#include "modbus_map.h"

#include <array>
#include <cstdint>
#include <string>

namespace panel {

/// One byte per holding register, low byte only (wb-mqtt-serial string channel).
struct LabelRegs {
    std::array<uint16_t, kLabelRegCount> data{};
};

/// Validate UTF-8 (no overlong, no surrogate). Does not require NUL terminator in buffer.
bool utf8_valid(const uint8_t* data, size_t len);

/// Pack up to 32 UTF-8 bytes; shorter labels zero-pad remainder.
LabelRegs label_pack(const std::string& text);

/// Read low bytes until the first 0x00; NUL-terminate @out (capacity kLabelByteLen + 1). Returns string length.
size_t label_regs_to_cstr(const uint16_t* regs, char* out);

} // namespace panel