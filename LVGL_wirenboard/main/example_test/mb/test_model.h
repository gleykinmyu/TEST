#pragma once

#include "mb/device_info.h"
#include "ui/button/button_bank.h"
#include "ui/palette.h"
#include "ui/props.h"

#include <cstdint>

namespace panel {

inline constexpr uint8_t kButtonCount = 6;
inline constexpr uint8_t kMapVersion = 2;

inline constexpr uint16_t kHoldEnabledBase = 0;
inline constexpr uint16_t kHoldColorBase = 6;
inline constexpr uint16_t kHoldLabelBase = 12;
inline constexpr uint16_t kHoldLabelStride = 32;
inline constexpr uint16_t kInDeviceInfoBase = 0;
inline constexpr uint16_t kInClickCounterBase = 100;
inline constexpr uint16_t kDiscPressedBase = 0;

static_assert(ButtonBank<kButtonCount>::offset<Enabled>() == kHoldEnabledBase);
static_assert(ButtonBank<kButtonCount>::offset<Color>() == kHoldColorBase);
static_assert(ButtonBank<kButtonCount>::offset<Text>() == kHoldLabelBase);
static_assert(ButtonBank<kButtonCount>::offset<ClickCounter>() == 0);
static_assert(ButtonBank<kButtonCount>::kHoldingRegs == 204);
static_assert(ButtonBank<kButtonCount>::kInputRegs == 6);
static_assert(ButtonBank<kButtonCount>::kDiscreteBits == 6);
static_assert(DeviceInfoBank::kInputRegs == 3);

struct TestModel {
    DeviceInfoBank info;
    ButtonBank<kButtonCount> buttons;

    void init(uint32_t boot_id);

    template<class Registrar>
    bool register_mb(Registrar& r) {
        if (!info.register_mb(r, DeviceInfoBank::kNoAddr, kInDeviceInfoBase,
                              DeviceInfoBank::kNoAddr)) {
            return false;
        }
        return buttons.register_mb(r, kHoldEnabledBase, kInClickCounterBase, kDiscPressedBase);
    }
};

} // namespace panel
