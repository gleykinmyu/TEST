#include "mech_regs.h"

#include "mb/utf8_label.h"

#include <cstring>
#include <string>

namespace panel {
namespace {

SystemInputRegs g_sys_input{};
ButtonBank<4> g_buttons{};
LabelBank<2> g_labels{};
LedBank<4> g_leds{};

} // namespace

void mech_regs_init(uint32_t boot_id) {
    std::memset(&g_sys_input, 0, sizeof(g_sys_input));
    g_sys_input.map_version = kMechMapVersion;
    g_sys_input.boot_id_hi = static_cast<uint16_t>(boot_id >> 16);
    g_sys_input.boot_id_lo = static_cast<uint16_t>(boot_id & 0xFFFF);

    for (size_t i = 0; i < 4; ++i) {
        g_buttons.holding.enabled[i] = 1;
        g_buttons.holding.color[i] = static_cast<uint16_t>(i % kColorCount);
        const char* caption = (i == 0 || i == 2) ? "ВВЕРХ" : "ВНИЗ";
        const LabelRegs packed = label_pack(caption);
        for (size_t j = 0; j < kTextRegCount; ++j) {
            g_buttons.holding.label[i][j] = packed.data[j];
        }
    }

    g_labels.holding.color[0] = 3;
    g_labels.holding.color[1] = 1;
    const LabelRegs m1 = label_pack("Механизм 1");
    const LabelRegs m2 = label_pack("Механизм 2");
    for (size_t j = 0; j < kTextRegCount; ++j) {
        g_labels.holding.text[0][j] = m1.data[j];
        g_labels.holding.text[1][j] = m2.data[j];
    }

    for (size_t i = 0; i < 4; ++i) {
        g_leds.holding.state[i] = 0;
        g_leds.holding.color[i] = (i % 2 == 0) ? static_cast<uint16_t>(7) : static_cast<uint16_t>(1);
    }
}

bool mech_regs_build_map(RegisterMap& map) {
    InputRegion sys_in{0, 3, reinterpret_cast<uint16_t*>(&g_sys_input)};
    if (!map.add_input(sys_in)) {
        return false;
    }
    if (!g_buttons.add_to(map, 0, 3, 0, true)) {
        return false;
    }
    if (!g_labels.add_to(map, 1000, true)) {
        return false;
    }
    return g_leds.add_to(map, 2000, true);
}

SystemInputRegs& mech_system_input() {
    return g_sys_input;
}

ButtonBank<4>& mech_buttons() {
    return g_buttons;
}

LabelBank<2>& mech_labels() {
    return g_labels;
}

LedBank<4>& mech_leds() {
    return g_leds;
}

} // namespace panel