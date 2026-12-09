#pragma once

#include <cstddef>
#include <cstdint>

namespace panel {

inline constexpr uint8_t kButtonCount = 6;
inline constexpr uint8_t kMapVersion = 1;
inline constexpr size_t kLabelByteLen = 32;
inline constexpr size_t kLabelRegCount = 32;

/// PDU holding register addresses (0-based).
inline constexpr uint16_t kHoldEnabledBase = 0;
inline constexpr uint16_t kHoldColorBase = 6;
inline constexpr uint16_t kHoldLabelBase = 32;
inline constexpr uint16_t kHoldLabelStride = 32;

inline constexpr uint16_t holding_enabled_reg(size_t button) {
    return static_cast<uint16_t>(kHoldEnabledBase + button);
}
inline constexpr uint16_t holding_color_reg(size_t button) {
    return static_cast<uint16_t>(kHoldColorBase + button);
}
inline constexpr uint16_t holding_label_reg(size_t button, size_t byte_index = 0) {
    return static_cast<uint16_t>(kHoldLabelBase + button * kHoldLabelStride + byte_index);
}

/// PDU input register addresses (0-based).
inline constexpr uint16_t kInMapVersion = 0;
inline constexpr uint16_t kInBootIdHi = 1;
inline constexpr uint16_t kInBootIdLo = 2;
inline constexpr uint16_t kInClickCounterBase = 3;

inline constexpr uint16_t input_click_counter_reg(size_t button) {
    return static_cast<uint16_t>(kInClickCounterBase + button);
}

/// PDU discrete input addresses (FC02, 0-based) — input_1…input_6 @ 0…5.
inline constexpr uint16_t kDiscInputBase = 0;
inline constexpr uint16_t kDiscInputCount = kButtonCount;
inline constexpr uint16_t kDiscInputMaxAddr = 5;

inline constexpr uint16_t discrete_input_reg(size_t button) {
    return static_cast<uint16_t>(kDiscInputBase + button);
}

/// Per-property bits in the lvgl_ui_task notification value (one bit per button per group).
inline constexpr uint32_t kDirtyEnabled = 1u << 0;
inline constexpr uint32_t kDirtyColor = 1u << 8;
inline constexpr uint32_t kDirtyLabel = 1u << 16;

inline constexpr uint32_t kDirtyAll =
    ((1u << kButtonCount) - 1u) | (((1u << kButtonCount) - 1u) << 8) |
    (((1u << kButtonCount) - 1u) << 16);

static_assert(kButtonCount <= 8, "dirty groups use 8 bits per property");
static_assert((kDirtyEnabled << (kButtonCount - 1)) < (1u << 8), "kDirtyEnabled span");
static_assert((kDirtyColor << (kButtonCount - 1)) < (1u << 16), "kDirtyColor span");
static_assert((kDirtyLabel << (kButtonCount - 1)) < (1u << 24), "kDirtyLabel span");

} // namespace panel