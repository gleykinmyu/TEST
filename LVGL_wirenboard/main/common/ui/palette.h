#pragma once

#include <cstdint>

namespace panel {

inline constexpr uint8_t kColorCount = 8;

struct PaletteColor {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

inline constexpr PaletteColor kPalette[kColorCount] = {
    {0x33, 0x99, 0xFF},
    {0x4C, 0xAF, 0x50},
    {0xFF, 0xC1, 0x07},
    {0xF4, 0x43, 0x36},
    {0x9C, 0x27, 0xB0},
    {0x00, 0x96, 0x88},
    {0xFF, 0x98, 0x00},
    {0x60, 0x7D, 0x8B},
};

// Out-of-range Modbus color index maps to palette[0].
inline constexpr PaletteColor palette_color(uint16_t index) {
    const uint8_t i = index < kColorCount ? static_cast<uint8_t>(index) : 0;
    return kPalette[i];
}

} // namespace panel