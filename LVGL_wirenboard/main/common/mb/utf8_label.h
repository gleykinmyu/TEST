#pragma once

#include "ui/props.h"

#include <array>
#include <cstdint>
#include <string>

namespace panel {

inline constexpr size_t kTextByteLen = kTextRegs;

/// One byte per holding register, low byte only (wb-mqtt-serial string channel).
struct LabelRegs {
    std::array<uint16_t, kTextRegs> data{};
};

bool utf8_valid(const uint8_t* data, size_t len);
LabelRegs label_pack(const std::string& text);
size_t label_regs_to_cstr(const uint16_t* regs, char* out);
size_t label_regs_to_display(const uint16_t* regs, size_t nregs, char* out, size_t out_size);

} // namespace panel