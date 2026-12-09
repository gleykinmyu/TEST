#pragma once

#include <cstdint>

namespace panel {

/// Eight accent colors for buttons (RGB565 for LVGL, RGB888 for host tests).
struct PaletteColor {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

inline constexpr PaletteColor kPalette[8] = {
    {0x33, 0x99, 0xFF}, // 0 blue
    {0x4C, 0xAF, 0x50}, // 1 green
    {0xFF, 0xC1, 0x07}, // 2 amber
    {0xF4, 0x43, 0x36}, // 3 red
    {0x9C, 0x27, 0xB0}, // 4 purple
    {0x00, 0x96, 0x88}, // 5 teal
    {0xFF, 0x98, 0x00}, // 6 orange
    {0x60, 0x7D, 0x8B}, // 7 blue-grey
};

inline constexpr uint8_t kPaletteCount = 8;

} // namespace panel