#pragma once

#include "mb/banks.h"
#include "mb/register_map.h"

#include <cstdint>

namespace panel {

inline constexpr uint8_t kMechMapVersion = 1;

struct SystemInputRegs {
    uint16_t map_version;
    uint16_t boot_id_hi;
    uint16_t boot_id_lo;
};

void mech_regs_init(uint32_t boot_id);
bool mech_regs_build_map(RegisterMap& map);

SystemInputRegs& mech_system_input();
ButtonBank<4>& mech_buttons();
LabelBank<2>& mech_labels();
LedBank<4>& mech_leds();

} // namespace panel