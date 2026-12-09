#pragma once

#include "mb/device_info.h"
#include "ui/button/button_bank.h"
#include "ui/label/label_bank.h"
#include "ui/led/led_bank.h"

#include <cstdint>

namespace panel {

inline constexpr uint8_t kMechMapVersion = 2;

inline constexpr uint16_t kMechInDeviceInfoBase = 0;
inline constexpr uint16_t kMechInClickBase = 100;
inline constexpr uint16_t kMechHoldButtonBase = 0;
inline constexpr uint16_t kMechDiscPressedBase = 0;
inline constexpr uint16_t kMechHoldLabelBase = 1000;
inline constexpr uint16_t kMechHoldLedBase = 2000;

struct MechModel {
    DeviceInfoBank info;
    ButtonBank<4> buttons;
    LabelBank<2> labels;
    LedBank<4> leds;

    void init(uint32_t boot_id);

    template<class Registrar>
    bool register_mb(Registrar& r) {
        if (!info.register_mb(r, DeviceInfoBank::kNoAddr, kMechInDeviceInfoBase,
                              DeviceInfoBank::kNoAddr)) {
            return false;
        }
        if (!buttons.register_mb(r, kMechHoldButtonBase, kMechInClickBase, kMechDiscPressedBase)) {
            return false;
        }
        if (!labels.register_mb(r, kMechHoldLabelBase)) {
            return false;
        }
        return leds.register_mb(r, kMechHoldLedBase);
    }
};

} // namespace panel