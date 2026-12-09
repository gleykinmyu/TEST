#pragma once

#include "mb/bank.h"
#include "mb/field.h"

#include <cstdint>

namespace panel {

struct MapVersion : RegisterField<1> {};
struct BootIdHi : RegisterField<1> {};
struct BootIdLo : RegisterField<1> {};

using DeviceInfoBank = Bank<1, Holding<>, Input<MapVersion, BootIdHi, BootIdLo>, Discrete<>>;

inline void device_info_init(DeviceInfoBank& bank, uint16_t map_version, uint32_t boot_id) {
    // Modbus slave not started yet — RegGuard not required for initial fill.
    bank.set<MapVersion>(0, map_version);
    bank.set<BootIdHi>(0, static_cast<uint16_t>(boot_id >> 16));
    bank.set<BootIdLo>(0, static_cast<uint16_t>(boot_id & 0xFFFF));
}

} // namespace panel