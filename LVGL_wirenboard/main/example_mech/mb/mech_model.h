#pragma once

#include "mb/device_info.h"
#include "ui/button/button_bank.h"
#include "ui/label/label_bank.h"
#include "ui/led/led_bank.h"

#include <cstdint>

namespace panel {

inline constexpr uint8_t kMechMapVersion = 4;

inline constexpr size_t kMotorCount = 11;
inline constexpr size_t kBlockCount = 5;
inline constexpr size_t kDirButtonCount = kMotorCount * 2;   // 22
inline constexpr size_t kPowerButtonCount = kBlockCount * 2;   // 10
inline constexpr size_t kButtonCount = kDirButtonCount + kPowerButtonCount; // 32
inline constexpr size_t kLimitLedCount = kMotorCount * 2;   // 22
inline constexpr size_t kPowerLedCount = kBlockCount;       // 5
inline constexpr size_t kLedCount = kLimitLedCount + kPowerLedCount; // 27

inline constexpr size_t motor_up_btn(size_t motor) { return motor * 2; }
inline constexpr size_t motor_down_btn(size_t motor) { return motor * 2 + 1; }
inline constexpr size_t block_on_btn(size_t block) { return kDirButtonCount + block * 2; }
inline constexpr size_t block_off_btn(size_t block) { return kDirButtonCount + block * 2 + 1; }
inline constexpr size_t motor_limit_up_led(size_t motor) { return motor * 2; }
inline constexpr size_t motor_limit_down_led(size_t motor) { return motor * 2 + 1; }
inline constexpr size_t block_power_led(size_t block) { return kLimitLedCount + block; }

inline constexpr uint16_t kMechInDeviceInfoBase = 0;
inline constexpr uint16_t kMechInClickBase = 100;
inline constexpr uint16_t kMechHoldButtonBase = 0;
inline constexpr uint16_t kMechDiscPressedBase = 0;
inline constexpr uint16_t kMechHoldStatusBase = 1089;
inline constexpr uint16_t kMechHoldLedBase = 2000;

struct MechModel {
    DeviceInfoBank info;
    ButtonBank<kButtonCount> buttons;
    LabelBank<1> status;
    LedBank<kLedCount> leds;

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
        if (!status.register_mb(r, kMechHoldStatusBase)) {
            return false;
        }
        return leds.register_mb(r, kMechHoldLedBase);
    }
};

} // namespace panel