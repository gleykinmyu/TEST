#include "mb/reg_format.h"
#include "mb/register_map.h"
#include "mb/utf8_label.h"
#include "test_regs.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kDirtyEnabled = 1u << 0;
constexpr uint32_t kDirtyColor = 1u << 8;
constexpr uint32_t kDirtyLabel = 1u << 16;

uint32_t dirty_mask_for_segment(uint16_t elem0, uint16_t elem1, uint32_t group_shift) {
    uint32_t mask = 0;
    for (uint16_t e = elem0; e < elem1; ++e) {
        mask |= (1u << e) << group_shift;
    }
    return mask;
}

uint32_t test_holding_dirty_bits(const panel::RegisterMap& map, uint16_t pdu_offset,
                                 size_t count) {
    if (count == 0) {
        return 0;
    }
    const panel::HoldingRegion* region = map.holding_at(0);
    assert(region != nullptr);
    const uint32_t range_end = static_cast<uint32_t>(pdu_offset) + static_cast<uint32_t>(count);
    uint32_t bits = 0;
    for (size_t si = 0; si < region->nsegs; ++si) {
        const panel::HoldingSegment& seg = region->segs[si];
        if (seg.dirty == nullptr) {
            continue;
        }
        const uint16_t span =
            seg.kind == panel::SegKind::Text
                ? static_cast<uint16_t>(seg.items * panel::kTextRegCount)
                : seg.items;
        const uint32_t seg_b = seg.offset;
        const uint32_t seg_e = seg.offset + span;
        if (static_cast<uint32_t>(pdu_offset) >= seg_e || range_end <= seg_b) {
            continue;
        }
        const uint32_t hit_b =
            static_cast<uint32_t>(pdu_offset) > seg_b ? pdu_offset : static_cast<uint16_t>(seg_b);
        const uint32_t hit_e = range_end < seg_e ? range_end : seg_e;
        if (seg.kind == panel::SegKind::Flag) {
            bits |= dirty_mask_for_segment(static_cast<uint16_t>(hit_b - seg_b),
                                           static_cast<uint16_t>(hit_e - seg_b), 0);
        } else if (seg.kind == panel::SegKind::ColorIndex) {
            bits |= dirty_mask_for_segment(static_cast<uint16_t>(hit_b - seg_b),
                                           static_cast<uint16_t>(hit_e - seg_b), 8);
        } else if (seg.kind == panel::SegKind::Text) {
            const uint16_t e0 =
                static_cast<uint16_t>((hit_b - seg_b) / panel::kTextRegCount);
            const uint16_t e1 = static_cast<uint16_t>(
                (hit_e - seg_b + panel::kTextRegCount - 1) / panel::kTextRegCount);
            bits |= dirty_mask_for_segment(e0, e1, 16);
        }
    }
    return bits;
}

uint16_t read_u16_be(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

void write_u16_be(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v >> 8);
    p[1] = static_cast<uint8_t>(v & 0xFF);
}

std::vector<uint16_t> bytes_to_regs(const uint8_t* bytes, size_t len) {
    std::vector<uint16_t> regs;
    regs.reserve(len);
    for (size_t i = 0; i < len; ++i) {
        regs.push_back(bytes[i]);
    }
    return regs;
}

uint16_t& holding_reg_at(panel::HoldingRegs& h, uint16_t pdu_addr) {
    return *reinterpret_cast<uint16_t*>(reinterpret_cast<uint8_t*>(&h) + pdu_addr * 2);
}

void mbc_like_holding_write(panel::HoldingRegs& h, uint16_t start_addr, const uint8_t* pdu_values,
                            uint16_t qty) {
    for (uint16_t i = 0; i < qty; ++i) {
        const uint16_t v = read_u16_be(pdu_values + i * 2);
        holding_reg_at(h, static_cast<uint16_t>(start_addr + i)) = v;
    }
}

void mbc_like_fc06(panel::HoldingRegs& h, uint8_t* pdu) {
    const uint16_t reg = read_u16_be(pdu + 1);
    const uint16_t v = read_u16_be(pdu + 3);
    holding_reg_at(h, reg) = v;
}

std::vector<uint8_t> make_fc06(uint16_t reg, uint16_t value) {
    std::vector<uint8_t> pdu{0x06, static_cast<uint8_t>(reg >> 8), static_cast<uint8_t>(reg & 0xFF),
                             static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value & 0xFF)};
    return pdu;
}

std::vector<uint8_t> make_fc03(uint16_t start, uint16_t qty) {
    return {0x03, static_cast<uint8_t>(start >> 8), static_cast<uint8_t>(start & 0xFF),
            static_cast<uint8_t>(qty >> 8), static_cast<uint8_t>(qty & 0xFF)};
}

std::vector<uint8_t> make_fc02(uint16_t start, uint16_t qty) {
    return {0x02, static_cast<uint8_t>(start >> 8), static_cast<uint8_t>(start & 0xFF),
            static_cast<uint8_t>(qty >> 8), static_cast<uint8_t>(qty & 0xFF)};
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

uint8_t run_fc06(panel::RegisterMap& map, panel::HoldingRegs& h, uint16_t reg, uint16_t value) {
    std::vector<uint8_t> pdu = make_fc06(reg, value);
    panel::WriteCtx ctx{};
    const uint8_t ex = map.prepare_write_single(pdu.data(), static_cast<uint16_t>(pdu.size()), ctx);
    if (ex != 0) {
        return ex;
    }
    mbc_like_fc06(h, pdu.data());
    map.restore_response(pdu.data(), ctx);
    map.commit_write(ctx);
    assert(read_u16_be(pdu.data() + 3) == value);
    return 0;
}

uint8_t run_fc16_label(panel::RegisterMap& map, panel::HoldingRegs& h, size_t btn,
                       const std::vector<uint16_t>& values) {
    const uint16_t start = panel::holding_label_reg(btn, 0);
    std::vector<uint8_t> pdu = make_fc16(start, values);
    pdu.resize(panel::kTextWritePduLen);
    uint16_t len = static_cast<uint16_t>(6 + values.size() * 2);
    panel::WriteCtx ctx{};
    const uint8_t ex = map.prepare_write_multiple(pdu.data(), len, ctx);
    if (ex != 0) {
        return ex;
    }
    const uint16_t final_start = read_u16_be(pdu.data() + 1);
    const uint16_t final_qty = read_u16_be(pdu.data() + 3);
    assert(final_qty == panel::kTextRegCount);
    mbc_like_holding_write(h, final_start, pdu.data() + 6, final_qty);
    map.restore_response(pdu.data(), ctx);
    map.commit_write(ctx);
    assert(read_u16_be(pdu.data() + 3) == values.size());
    (void)final_start;
    return 0;
}

uint8_t prep_fc16_label(panel::RegisterMap& map, uint8_t* pdu, uint16_t& len, uint16_t& orig_qty) {
    panel::WriteCtx ctx{};
    orig_qty = 0;
    const uint8_t ex = map.prepare_write_multiple(pdu, len, ctx);
    if (ex == 0) {
        orig_qty = ctx.orig;
    }
    return ex;
}

} // namespace

int run_modbus_rules_tests() {
    panel::test_regs_init(0x12345678u);
    panel::RegisterMap map{};
    assert(panel::test_regs_build_map(map));
    panel::Registers& regs = panel::test_regs_data();

    assert(map.check_read_holding(make_fc03(0, 0).data(), 5) == 0x02);
    assert(map.check_read_holding(make_fc03(0, 1).data(), 5) == 0);
    assert(map.check_read_holding(make_fc03(0, 1).data(), 4) == 0);
    std::vector<uint8_t> fc04{0x04, 0, 0, 0, 0};
    assert(map.check_read_input(fc04.data(), 5) == 0x02);

    assert(map.check_read_discrete(make_fc02(0, 0).data(), 5) == 0x03);
    assert(map.check_read_discrete(make_fc02(0, 126).data(), 5) == 0x03);
    assert(map.check_read_discrete(make_fc02(0, 6).data(), 5) == 0);
    assert(map.check_read_discrete(make_fc02(0, 1).data(), 5) == 0);
    assert(map.check_read_discrete(make_fc02(6, 1).data(), 5) == 0x02);
    assert(map.check_read_discrete(make_fc02(5, 2).data(), 5) == 0x02);
    assert(map.check_read_discrete(make_fc02(0, 8).data(), 5) == 0x02);
    assert(map.check_read_discrete(make_fc02(0, 6).data(), 4) == 0);

    assert(run_fc06(map, regs.holding, 0, 5) == 0);
    assert(regs.holding.enabled[0] == 1);

    assert(run_fc06(map, regs.holding, panel::holding_color_reg(0), 7) == 0);
    assert(regs.holding.color[0] == 7);
    assert(run_fc06(map, regs.holding, panel::holding_color_reg(0), 5) == 0);
    assert(regs.holding.color[0] == 5);
    std::vector<uint8_t> bad_color = make_fc06(panel::holding_color_reg(0), 8);
    panel::WriteCtx bctx{};
    assert(map.prepare_write_single(bad_color.data(), 5, bctx) == 0x03);

    panel::WriteCtx orig{};
    assert(map.prepare_write_single(make_fc06(12, 1).data(), 5, orig) == 0x02);
    assert(map.prepare_write_single(make_fc06(32, 1).data(), 5, orig) == 0x02);
    assert(map.prepare_write_single(make_fc06(224, 1).data(), 5, orig) == 0x02);
    assert(map.prepare_write_single(make_fc06(300, 1).data(), 5, orig) == 0x02);

    const std::string cyr = "Тест";
    const panel::LabelRegs packed = panel::label_pack(cyr);
    std::vector<uint16_t> full(packed.data.begin(), packed.data.end());
    assert(run_fc16_label(map, regs.holding, 0, full) == 0);
    char lbl[panel::kLabelByteLen + 1];
    assert(panel::label_regs_to_cstr(regs.holding.label[0], lbl) == cyr.size());
    assert(std::strcmp(lbl, cyr.c_str()) == 0);

    const std::string long_label = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345";
    assert(long_label.size() == panel::kLabelByteLen);
    const panel::LabelRegs long_packed = panel::label_pack(long_label);
    std::vector<uint16_t> long_regs(long_packed.data.begin(), long_packed.data.end());
    assert(run_fc16_label(map, regs.holding, 0, long_regs) == 0);

    const std::vector<uint16_t> partial =
        bytes_to_regs(reinterpret_cast<const uint8_t*>("OK"), 2);
    assert(run_fc16_label(map, regs.holding, 0, partial) == 0);
    panel::label_regs_to_cstr(regs.holding.label[0], lbl);
    assert(std::string(lbl) == "OK");
    for (size_t i = 2; i < panel::kLabelRegCount; ++i) {
        assert(regs.holding.label[0][i] == 0);
    }

    std::vector<uint16_t> high_byte{0x4141};
    assert(run_fc16_label(map, regs.holding, 0, high_byte) == 0);
    assert((regs.holding.label[0][0] & 0xFF) == 0x41);

    std::vector<uint16_t> invalid{0x00FF};
    const uint16_t start_lbl = panel::holding_label_reg(0, 0);
    std::vector<uint8_t> bad_utf = make_fc16(start_lbl, invalid);
    bad_utf.resize(panel::kTextWritePduLen);
    uint16_t blen = 8;
    uint16_t oqty = 0;
    const auto pdu_before = bad_utf;
    uint16_t hold_before[panel::kLabelRegCount];
    std::memcpy(hold_before, regs.holding.label[0], sizeof(hold_before));
    assert(prep_fc16_label(map, bad_utf.data(), blen, oqty) == 0x03);
    assert(blen == 8);
    assert(bad_utf == pdu_before);
    assert(std::memcmp(regs.holding.label[0], hold_before, sizeof(hold_before)) == 0);

    std::vector<uint16_t> with_nul = {0x0041, 0x0042, 0x0000, 0x0058};
    assert(run_fc16_label(map, regs.holding, 1, with_nul) == 0);
    assert(panel::label_regs_to_cstr(regs.holding.label[1], lbl) == 2);
    assert(regs.holding.label[1][3] == 0);

    uint16_t rlen = 0;
    uint16_t rq = 0;
    std::vector<uint8_t> fc16_enabled = make_fc16(panel::holding_enabled_reg(0), {1});
    fc16_enabled.resize(panel::kTextWritePduLen);
    rlen = 8;
    assert(prep_fc16_label(map, fc16_enabled.data(), rlen, rq) == 0x02);
    assert(run_fc16_label(map, regs.holding, 0,
                          bytes_to_regs(reinterpret_cast<const uint8_t*>("x"), 1)) == 0);
    std::vector<uint8_t> fc16_reserved = make_fc16(12, {1});
    fc16_reserved.resize(panel::kTextWritePduLen);
    rlen = 8;
    assert(prep_fc16_label(map, fc16_reserved.data(), rlen, rq) == 0x02);

    std::vector<uint8_t> fc16_224 = make_fc16(224, {1});
    fc16_224.resize(panel::kTextWritePduLen);
    rlen = 8;
    assert(prep_fc16_label(map, fc16_224.data(), rlen, rq) == 0x02);

    std::vector<uint8_t> fc16_off = make_fc16(panel::holding_label_reg(0, 1), {0x0041});
    fc16_off.resize(panel::kTextWritePduLen);
    rlen = 8;
    assert(prep_fc16_label(map, fc16_off.data(), rlen, rq) == 0x03);

    std::vector<uint16_t> two_regs{0x0041, 0x0042};
    std::vector<uint8_t> fc16_trunc = make_fc16(start_lbl, two_regs);
    rlen = static_cast<uint16_t>(fc16_trunc.size() - 1);
    assert(rlen < 6 + two_regs.size() * 2);
    rq = 0;
    assert(prep_fc16_label(map, fc16_trunc.data(), rlen, rq) == 0x03);
    assert(rq == 0);

    std::vector<uint16_t> too_many(panel::kLabelRegCount + 1, 0x0041);
    std::vector<uint8_t> fc16_many = make_fc16(start_lbl, too_many);
    rlen = static_cast<uint16_t>(fc16_many.size());
    fc16_many.resize(panel::kTextWritePduLen);
    assert(prep_fc16_label(map, fc16_many.data(), rlen, rq) == 0x03);

    std::vector<uint16_t> ack_vals = {0x0041};
    std::vector<uint8_t> ack_pdu = make_fc16(start_lbl, ack_vals);
    ack_pdu.resize(panel::kTextWritePduLen);
    uint16_t ack_len = 8;
    uint16_t ack_orig = 0;
    panel::WriteCtx ack_ctx{};
    assert(map.prepare_write_multiple(ack_pdu.data(), ack_len, ack_ctx) == 0);
    assert(ack_ctx.orig == 1);
    map.restore_response(ack_pdu.data(), ack_ctx);
    assert(read_u16_be(ack_pdu.data() + 3) == 1);

    assert(test_holding_dirty_bits(map, 0, 1) == (kDirtyEnabled << 0));
    assert(test_holding_dirty_bits(map, panel::holding_color_reg(1), 1) == (kDirtyColor << 1));
    assert(test_holding_dirty_bits(map, panel::holding_label_reg(2, 0), panel::kLabelRegCount) ==
           (kDirtyLabel << 2));
    assert(test_holding_dirty_bits(map, 0, 12) ==
           ((((1u << panel::kButtonCount) - 1u) << 0) |
            (((1u << panel::kButtonCount) - 1u) << 8)));
    assert(test_holding_dirty_bits(map, 12, 20) == 0u);
    assert(test_holding_dirty_bits(map, 224, 1) == 0u);
    assert(test_holding_dirty_bits(map, 1000, 5) == 0u);
    assert(test_holding_dirty_bits(map, 5, 0) == 0u);

    return 0;
}