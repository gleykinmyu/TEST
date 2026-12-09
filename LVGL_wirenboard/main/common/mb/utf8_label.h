#pragma once

#include "mb/reg_format.h"

#include <array>
#include <cstdint>
#include <string>

namespace panel {

inline constexpr size_t kLabelRegCount = kTextRegCount;
inline constexpr size_t kLabelByteLen = kTextByteLen;

/// One byte per holding register, low byte only (wb-mqtt-serial string channel).
struct LabelRegs {
    std::array<uint16_t, kTextRegCount> data{};
};

bool utf8_valid(const uint8_t* data, size_t len);
LabelRegs label_pack(const std::string& text);
size_t label_regs_to_cstr(const uint16_t* regs, char* out);

} // namespace panel