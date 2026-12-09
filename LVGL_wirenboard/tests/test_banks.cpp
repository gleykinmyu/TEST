#include "mb/bits.h"
#include "mb/banks.h"
#include "mb/reg_format.h"
#include "mb/reg_lock.h"
#include "mb/register_map.h"
#include "mech_regs.h"
#include "test_regs.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

uint16_t read_u16_be(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

void write_u16_be(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v >> 8);
    p[1] = static_cast<uint8_t>(v & 0xFF);
}

void mbc_like_holding_write(uint16_t* mem, uint16_t region_start, uint16_t start_addr,
                            const uint8_t* pdu_values, uint16_t qty) {
    const uint16_t rel = static_cast<uint16_t>(start_addr - region_start);
    for (uint16_t i = 0; i < qty; ++i) {
        mem[rel + i] = read_u16_be(pdu_values + i * 2);
    }
}

std::vector<uint8_t> make_fc03(uint16_t start, uint16_t qty) {
    return {0x03, static_cast<uint8_t>(start >> 8), static_cast<uint8_t>(start & 0xFF),
            static_cast<uint8_t>(qty >> 8), static_cast<uint8_t>(qty & 0xFF)};
}

std::vector<uint8_t> make_fc04(uint16_t start, uint16_t qty) {
    return {0x04, static_cast<uint8_t>(start >> 8), static_cast<uint8_t>(start & 0xFF),
            static_cast<uint8_t>(qty >> 8), static_cast<uint8_t>(qty & 0xFF)};
}

std::vector<uint8_t> make_fc06(uint16_t reg, uint16_t value) {
    return {0x06, static_cast<uint8_t>(reg >> 8), static_cast<uint8_t>(reg & 0xFF),
            static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value & 0xFF)};
}

std::vector<uint8_t> make_fc16(uint16_t start, const std::vector<uint16_t>& values) {
    std::vector<uint8_t> pdu(6 + values.size() * 2);
    pdu[0] = 0x10;
    write_u16_be(pdu.data() + 1, start);
    write_u16_be(pdu.data() + 3, static_cast<uint16_t>(values.size()));
    pdu[5] = static_cast<uint8_t>(values.size() * 2);
    for (size_t i = 0; i < values.size(); ++i) {
        write_u16_be(pdu.data() + 6 + i * 2, values[i]);
    }
    return pdu;
}

uint8_t run_fc16_write(panel::RegisterMap& map, uint16_t* mem, uint16_t region_start,
                       uint16_t start, const std::vector<uint16_t>& values) {
    std::vector<uint8_t> pdu = make_fc16(start, values);
    pdu.resize(panel::kTextWritePduLen);
    uint16_t len = static_cast<uint16_t>(pdu.size());
    if (values.size() * 2 + 6 < len) {
        len = static_cast<uint16_t>(6 + values.size() * 2);
    }
    panel::WriteCtx ctx{};
    const uint8_t ex = map.prepare_write_multiple(pdu.data(), len, ctx);
    if (ex != 0) {
        return ex;
    }
    mbc_like_holding_write(mem, region_start, ctx.start, pdu.data() + 6, ctx.qty);
    map.commit_write(ctx);
    return 0;
}

} // namespace

int run_banks_tests() {
    panel::mech_regs_init(1);
    panel::RegisterMap mech{};
    assert(panel::mech_regs_build_map(mech));

    assert(offsetof(panel::ButtonBank<4>::Holding, enabled) == 0);
    assert(offsetof(panel::ButtonBank<4>::Holding, color) == 4 * sizeof(uint16_t));
    assert(offsetof(panel::ButtonBank<4>::Holding, label) == 8 * sizeof(uint16_t));
    assert(sizeof(panel::ButtonBank<4>::Holding) == (4 + 4 + 4 * panel::kTextRegCount) * 2);

    assert(sizeof(panel::LabelBank<2>::Holding) == (2 + 2 * panel::kTextRegCount) * 2);
    assert(sizeof(panel::LedBank<4>::Holding) == 8 * 2);

    auto& buttons = panel::mech_buttons();
    auto& labels = panel::mech_labels();
    auto& leds = panel::mech_leds();
    const panel::ButtonView bv = buttons.view();
    const panel::LabelView lv = labels.view();
    const panel::LedView ledv = leds.view();
    assert(bv.enabled != lv.color);
    assert(bv.color != ledv.color);
    assert(bv.enabled[0] == buttons.holding.enabled[0]);
    assert(lv.color[0] == labels.holding.color[0]);
    assert(ledv.state[0] == leds.holding.state[0]);

    panel::RegisterMap overlap{};
    uint16_t mem_a[4]{};
    uint16_t mem_b[4]{};
    panel::HoldingSegment seg_a{0, 4, panel::SegKind::Flag, nullptr, nullptr, nullptr};
    panel::HoldingSegment seg_b{0, 4, panel::SegKind::Flag, nullptr, nullptr, nullptr};
    panel::HoldingRegion ra{0, 4, mem_a, &seg_a, 1, true};
    panel::HoldingRegion rb{2, 4, mem_b, &seg_b, 1, true};
    assert(overlap.add_holding(ra));
    assert(!overlap.add_holding(rb));

    panel::RegisterMap disc_map{};
    uint8_t d1[panel::discrete_storage_bytes(4)]{};
    uint8_t d2[panel::discrete_storage_bytes(4)]{};
    panel::DiscreteRegion dd1{0, 4, d1, panel::discrete_storage_bytes(4)};
    panel::DiscreteRegion dd2{1, 4, d2, panel::discrete_storage_bytes(4)};
    assert(disc_map.add_discrete(dd1));
    assert(!disc_map.add_discrete(dd2));

    panel::RegisterMap bounds{};
    uint16_t big[2]{};
    panel::HoldingSegment seg_big{0, 2, panel::SegKind::Flag, nullptr, nullptr, nullptr};
    panel::HoldingRegion rbig{65535, 2, big, &seg_big, 1, true};
    assert(!bounds.add_holding(rbig));

    buttons.dirty.enabled.store(0);
    assert(run_fc16_write(mech, reinterpret_cast<uint16_t*>(&buttons.holding), 0, 0,
                          {0, 0, 0, 0}) == 0);
    assert(buttons.dirty.enabled.load() == 0xFu);

    buttons.dirty.color.store(0);
    assert(run_fc16_write(mech, reinterpret_cast<uint16_t*>(&buttons.holding), 0, 5, {1, 2}) == 0);
    assert(buttons.dirty.color.load() == 0x6u);

    buttons.dirty.enabled.store(0);
    buttons.dirty.color.store(0);
    assert(run_fc16_write(mech, reinterpret_cast<uint16_t*>(&buttons.holding), 0, 2,
                          {1, 1, 2, 2}) == 0);
    assert(buttons.dirty.enabled.load() == 0xCu);
    assert(buttons.dirty.color.load() == 0x3u);

    const uint16_t label3_start = static_cast<uint16_t>(8 + 3 * panel::kTextRegCount);
    labels.dirty.text.store(0);
    std::vector<uint16_t> txt(panel::kTextRegCount, 0x0041);
    assert(run_fc16_write(mech, reinterpret_cast<uint16_t*>(&buttons.holding), 0, label3_start,
                          txt) == 0);
    assert(buttons.dirty.label.load() == 0x8u);

    {
        panel::WriteCtx wctx{};
        assert(mech.prepare_write_single(make_fc06(2007, 1).data(), 5, wctx) == 0);
    }
    {
        panel::WriteCtx wctx{};
        assert(mech.prepare_write_single(make_fc06(135, 1).data(), 5, wctx) == 0x02);
    }
    {
        panel::WriteCtx wctx{};
        assert(mech.prepare_write_single(make_fc06(136, 1).data(), 5, wctx) == 0x02);
    }
    assert(run_fc16_write(mech, reinterpret_cast<uint16_t*>(&leds.holding), 2000, 2007, {1}) ==
           0);
    assert(run_fc16_write(mech, reinterpret_cast<uint16_t*>(&labels.holding), 1000, 1034, txt) ==
           0);

    assert(mech.check_read_holding(make_fc03(500, 1).data(), 5) == 0x02);
    {
        panel::WriteCtx wctx{};
        assert(mech.prepare_write_single(make_fc06(136, 0).data(), 5, wctx) == 0x02);
    }
    std::vector<uint8_t> fc16_gap = make_fc16(1066, {0});
    uint16_t flen = static_cast<uint16_t>(fc16_gap.size());
    {
        panel::WriteCtx wctx{};
        assert(mech.prepare_write_multiple(fc16_gap.data(), flen, wctx) == 0x02);
    }

    assert(mech.check_read_holding(make_fc03(135, 3).data(), 5) == 0x02);
    assert(mech.check_read_holding(make_fc03(2007, 2).data(), 5) == 0x02);
    assert(mech.check_read_input(make_fc04(2, 2).data(), 5) == 0x02);
    assert(mech.check_read_input(make_fc04(0, 7).data(), 5) == 0x02);

    panel::set_bit(buttons.pressed, 0, true);
    panel::set_bit(buttons.pressed, 1, true);
    const int depth_before = panel::reg_lock_depth_for_test();
    panel::WriteCtx hook_ctx{};
    std::vector<uint8_t> fc06_dis = make_fc06(0, 0);
    assert(mech.prepare_write_single(fc06_dis.data(), 5, hook_ctx) == 0);
    buttons.holding.enabled[0] = read_u16_be(fc06_dis.data() + 3);
    mech.commit_write(hook_ctx);
    assert(panel::reg_lock_depth_for_test() == depth_before);
    assert(!panel::get_bit(buttons.pressed, 0));
    assert(panel::get_bit(buttons.pressed, 1));

    panel::ButtonDirty& bd = buttons.dirty;
    bd.enabled.store(0);
    bd.enabled.fetch_or(1u, std::memory_order_relaxed);
    const auto snap = panel::take(bd);
    assert(snap.enabled == 1u);
    bd.enabled.fetch_or(1u, std::memory_order_relaxed);
    assert(bd.enabled.load() != 0);

    panel::test_regs_init(0);
    panel::RegisterMap test_map{};
    assert(panel::test_regs_build_map(test_map));
    std::vector<uint8_t> fc16_num = make_fc16(0, {1, 1});
    uint16_t nlen = static_cast<uint16_t>(fc16_num.size());
    {
        panel::WriteCtx wctx{};
        assert(test_map.prepare_write_multiple(fc16_num.data(), nlen, wctx) == 0x02);
    }

    return 0;
}