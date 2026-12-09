#include "test_regs.h"

#include "mb/bits.h"
#include "mb/utf8_label.h"

#include <cstring>
#include <string>

namespace panel {
namespace {

Registers g_regs{};
ButtonDirty g_button_dirty{};
ButtonView g_button_view{};
std::array<HoldingSegment, 5> g_hold_segs{};
HoldingRegion g_holding_region{};

} // namespace

void test_regs_init(uint32_t boot_id) {
    std::memset(&g_regs, 0, sizeof(g_regs));
    g_button_dirty.enabled.store(0, std::memory_order_relaxed);
    g_button_dirty.color.store(0, std::memory_order_relaxed);
    g_button_dirty.label.store(0, std::memory_order_relaxed);
    for (size_t i = 0; i < kButtonCount; ++i) {
        g_regs.holding.enabled[i] = 1;
        g_regs.holding.color[i] = static_cast<uint16_t>(i % kColorCount);
        const std::string text = "Кнопка " + std::to_string(i + 1);
        const LabelRegs packed = label_pack(text);
        for (size_t j = 0; j < kTextRegCount; ++j) {
            g_regs.holding.label[i][j] = packed.data[j];
        }
    }
    g_regs.input.map_version = kMapVersion;
    g_regs.input.boot_id_hi = static_cast<uint16_t>(boot_id >> 16);
    g_regs.input.boot_id_lo = static_cast<uint16_t>(boot_id & 0xFFFF);

    g_button_view = ButtonView{kButtonCount,
                                 g_regs.holding.enabled,
                                 g_regs.holding.color,
                                 g_regs.holding.label,
                                 g_regs.input.click_count,
                                 g_regs.discrete,
                                 &g_button_dirty};
}

bool test_regs_build_map(RegisterMap& map) {
    g_hold_segs[0] = HoldingSegment{0,
                                    kButtonCount,
                                    SegKind::Flag,
                                    &g_button_dirty.enabled,
                                    button_enabled_written,
                                    &g_button_view};
    g_hold_segs[1] = HoldingSegment{kHoldColorBase,
                                    kButtonCount,
                                    SegKind::ColorIndex,
                                    &g_button_dirty.color,
                                    nullptr,
                                    nullptr};
    g_hold_segs[2] = HoldingSegment{kHoldReservedBase,
                                    20,
                                    SegKind::Reserved,
                                    nullptr,
                                    nullptr,
                                    nullptr};
    g_hold_segs[3] = HoldingSegment{kHoldLabelBase,
                                    kButtonCount,
                                    SegKind::Text,
                                    &g_button_dirty.label,
                                    nullptr,
                                    nullptr};
    g_hold_segs[4] = HoldingSegment{kHoldLegacyTail,
                                    1,
                                    SegKind::Reserved,
                                    nullptr,
                                    nullptr,
                                    nullptr};

    g_holding_region = HoldingRegion{0,
                                     static_cast<uint16_t>(kHoldingRegCount),
                                     reinterpret_cast<uint16_t*>(&g_regs.holding),
                                     g_hold_segs.data(),
                                     g_hold_segs.size(),
                                     false};

    if (!map.add_holding(g_holding_region)) {
        return false;
    }

    InputRegion input{0, static_cast<uint16_t>(kInputRegCount),
                      reinterpret_cast<uint16_t*>(&g_regs.input)};
    if (!map.add_input(input)) {
        return false;
    }

    DiscreteRegion disc{kDiscInputBase,
                        kButtonCount,
                        g_regs.discrete,
                        discrete_storage_bytes(kButtonCount)};
    return map.add_discrete(disc);
}

Registers& test_regs_data() {
    return g_regs;
}

ButtonView test_regs_button_view() {
    return g_button_view;
}

} // namespace panel