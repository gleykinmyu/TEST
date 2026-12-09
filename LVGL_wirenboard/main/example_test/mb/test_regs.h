#pragma once

#include "mb/banks.h"
#include "mb/reg_format.h"
#include "mb/register_map.h"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace panel {

inline constexpr uint8_t kButtonCount = 6;
inline constexpr uint8_t kMapVersion = 1;

inline constexpr uint16_t kHoldEnabledBase = 0;
inline constexpr uint16_t kHoldColorBase = 6;
inline constexpr uint16_t kHoldReservedBase = 12;
inline constexpr uint16_t kHoldLabelBase = 32;
inline constexpr uint16_t kHoldLabelStride = 32;
inline constexpr uint16_t kHoldLegacyTail = 224;

inline constexpr uint16_t holding_enabled_reg(size_t button) {
    return static_cast<uint16_t>(kHoldEnabledBase + button);
}
inline constexpr uint16_t holding_color_reg(size_t button) {
    return static_cast<uint16_t>(kHoldColorBase + button);
}
inline constexpr uint16_t holding_label_reg(size_t button, size_t byte_index = 0) {
    return static_cast<uint16_t>(kHoldLabelBase + button * kHoldLabelStride + byte_index);
}

inline constexpr uint16_t kInMapVersion = 0;
inline constexpr uint16_t kInBootIdHi = 1;
inline constexpr uint16_t kInBootIdLo = 2;
inline constexpr uint16_t kInClickCounterBase = 3;

inline constexpr uint16_t kDiscInputBase = 0;
inline constexpr uint16_t kDiscInputMaxAddr = 5;

struct HoldingRegs {
    uint16_t enabled[kButtonCount];
    uint16_t color[kButtonCount];
    uint16_t reserved[20];
    uint16_t label[kButtonCount][kTextRegCount];
    uint16_t legacy_tail;
};

struct InputRegs {
    uint16_t map_version;
    uint16_t boot_id_hi;
    uint16_t boot_id_lo;
    uint16_t click_count[kButtonCount];
};

struct Registers {
    HoldingRegs holding;
    InputRegs input;
    uint8_t discrete[discrete_storage_bytes(kButtonCount)];
};

inline constexpr size_t kHoldingRegCount = 225;
inline constexpr size_t kInputRegCount = 9;

static_assert(kHoldingRegCount ==
              static_cast<size_t>(kHoldLabelBase + (kButtonCount - 1) * kHoldLabelStride +
                                  kTextRegCount) +
                  1);
static_assert(kInputRegCount == static_cast<size_t>(kInClickCounterBase + kButtonCount));

static_assert(offsetof(HoldingRegs, enabled) == static_cast<size_t>(kHoldEnabledBase) * 2);
static_assert(offsetof(HoldingRegs, color) == static_cast<size_t>(kHoldColorBase) * 2);
static_assert(offsetof(HoldingRegs, label) == static_cast<size_t>(kHoldLabelBase) * 2);
static_assert(offsetof(HoldingRegs, legacy_tail) == static_cast<size_t>(224) * 2);
static_assert(sizeof(HoldingRegs) == kHoldingRegCount * 2);

static_assert(offsetof(InputRegs, map_version) == static_cast<size_t>(kInMapVersion) * 2);
static_assert(offsetof(InputRegs, click_count) == static_cast<size_t>(kInClickCounterBase) * 2);
static_assert(sizeof(InputRegs) == kInputRegCount * 2);

static_assert(std::is_standard_layout_v<HoldingRegs>);
static_assert(std::is_standard_layout_v<InputRegs>);

void test_regs_init(uint32_t boot_id);
bool test_regs_build_map(RegisterMap& map);
Registers& test_regs_data();
ButtonView test_regs_button_view();

} // namespace panel