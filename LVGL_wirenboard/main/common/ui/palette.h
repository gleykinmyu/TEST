#pragma once

#include "mb/reg_format.h"

#include <cstdint>

namespace panel {

struct PaletteColor {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

inline constexpr PaletteColor kPalette[8] = {
    {0x33, 0x99, 0xFF},
    {0x4C, 0xAF, 0x50},
    {0xFF, 0xC1, 0x07},
    {0xF4, 0x43, 0x36},
    {0x9C, 0x27, 0xB0},
    {0x00, 0x96, 0x88},
    {0xFF, 0x98, 0x00},
    {0x60, 0x7D, 0x8B},
};

inline constexpr uint8_t kPaletteCount = 8;
static_assert(kPaletteCount == kColorCount, "palette must cover every register color index");

} // namespace panel