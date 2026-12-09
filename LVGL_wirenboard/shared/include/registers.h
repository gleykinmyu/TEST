#pragma once

#include "modbus_map.h"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace panel {

/// Holding registers PDU 0..224 (single Modbus area).
struct HoldingRegs {
    uint16_t enabled[kButtonCount];
    uint16_t color[kButtonCount];
    uint16_t reserved[20];
    uint16_t label[kButtonCount][kLabelRegCount];
    uint16_t legacy_tail;
};

struct InputRegs {
    uint16_t map_version;
    uint16_t boot_id_hi;
    uint16_t boot_id_lo;
    uint16_t click_count[kButtonCount];
};

inline constexpr size_t kDiscreteBytes = 1;
/// Extra byte for mb_util_get_bits() (byte_offset + 1); not part of registered area size.
inline constexpr size_t kDiscreteGuardBytes = 1;

struct Registers {
    HoldingRegs holding;
    InputRegs input;
    uint8_t discrete[kDiscreteBytes + kDiscreteGuardBytes];
};

inline constexpr size_t kHoldingRegCount = 225;
inline constexpr size_t kInputRegCount = 9;

static_assert(kHoldingRegCount ==
                  static_cast<size_t>(kHoldLabelBase + (kButtonCount - 1) * kHoldLabelStride +
                                      kLabelRegCount) +
                      1,
              "kHoldingRegCount");
static_assert(kInputRegCount == static_cast<size_t>(kInClickCounterBase + kButtonCount),
              "kInputRegCount");

static_assert(offsetof(HoldingRegs, enabled) == static_cast<size_t>(kHoldEnabledBase) * 2);
static_assert(offsetof(HoldingRegs, color) == static_cast<size_t>(kHoldColorBase) * 2);
static_assert(offsetof(HoldingRegs, label) == static_cast<size_t>(kHoldLabelBase) * 2);
static_assert(offsetof(HoldingRegs, legacy_tail) == static_cast<size_t>(224) * 2);
static_assert(sizeof(HoldingRegs) == kHoldingRegCount * 2);

static_assert(offsetof(InputRegs, map_version) == static_cast<size_t>(kInMapVersion) * 2);
static_assert(offsetof(InputRegs, boot_id_hi) == static_cast<size_t>(kInBootIdHi) * 2);
static_assert(offsetof(InputRegs, boot_id_lo) == static_cast<size_t>(kInBootIdLo) * 2);
static_assert(offsetof(InputRegs, click_count) == static_cast<size_t>(kInClickCounterBase) * 2);
static_assert(sizeof(InputRegs) == kInputRegCount * 2);

static_assert(std::is_standard_layout_v<HoldingRegs>);
static_assert(std::is_trivially_copyable_v<HoldingRegs>);
static_assert(std::is_standard_layout_v<InputRegs>);
static_assert(std::is_trivially_copyable_v<InputRegs>);
static_assert(std::is_standard_layout_v<Registers>);
static_assert(std::is_trivially_copyable_v<Registers>);

inline bool get_bit(const uint8_t* bits, size_t index) {
    return (bits[index / 8] & static_cast<uint8_t>(1u << (index % 8))) != 0;
}

inline void set_bit(uint8_t* bits, size_t index, bool value) {
    const uint8_t mask = static_cast<uint8_t>(1u << (index % 8));
    if (value) {
        bits[index / 8] |= mask;
    } else {
        bits[index / 8] &= static_cast<uint8_t>(~mask);
    }
}

void registers_init(Registers& r, uint32_t boot_id);

} // namespace panel