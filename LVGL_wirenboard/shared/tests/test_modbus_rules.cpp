#include "modbus_map.h"
#include "modbus_rules.h"
#include "registers.h"
#include "utf8_label.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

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

uint8_t run_fc06(panel::HoldingRegs& h, uint16_t reg, uint16_t value) {
    std::vector<uint8_t> pdu = make_fc06(reg, value);
    uint16_t original = 0;
    const uint8_t ex = panel::prepare_write_single(pdu.data(), static_cast<uint16_t>(pdu.size()),
                                                   original);
    if (ex != 0) {
        return ex;
    }
    mbc_like_fc06(h, pdu.data());
    panel::restore_write_single(pdu.data(), original);
    assert(read_u16_be(pdu.data() + 3) == value);
    return 0;
}

uint8_t run_fc16_label(panel::HoldingRegs& h, size_t btn, const std::vector<uint16_t>& values) {
    const uint16_t start = panel::holding_label_reg(btn, 0);
    std::vector<uint8_t> pdu = make_fc16(start, values);
    pdu.resize(panel::kLabelWritePduLen);
    uint16_t len = static_cast<uint16_t>(6 + values.size() * 2);
    const std::vector<uint8_t> pdu_before(pdu.begin(), pdu.begin() + len);
    uint16_t original_qty = 0;
    const uint8_t ex = panel::prepare_write_label(pdu.data(), len, original_qty);
    if (ex != 0) {
        return ex;
    }
    const uint16_t final_start = read_u16_be(pdu.data() + 1);
    const uint16_t final_qty = read_u16_be(pdu.data() + 3);
    assert(final_qty == panel::kLabelRegCount);
    mbc_like_holding_write(h, final_start, pdu.data() + 6, final_qty);
    panel::restore_write_multi_qty(pdu.data(), original_qty);
    assert(read_u16_be(pdu.data() + 3) == values.size());
    (void)pdu_before;
    return 0;
}

} // namespace

int run_modbus_rules_tests() {
    panel::Registers regs{};
    panel::registers_init(regs, 0x12345678u);

    assert(panel::check_read_regs(make_fc03(0, 0).data(), 5) == 0x02);
    assert(panel::check_read_regs(make_fc03(0, 1).data(), 5) == 0);
    assert(panel::check_read_regs(make_fc03(0, 1).data(), 4) == 0);
    std::vector<uint8_t> fc04{0x04, 0, 0, 0, 0};
    assert(panel::check_read_regs(fc04.data(), 5) == 0x02);

    assert(panel::check_read_discrete(make_fc02(0, 0).data(), 5) == 0x03);
    assert(panel::check_read_discrete(make_fc02(0, 126).data(), 5) == 0x03);
    assert(panel::check_read_discrete(make_fc02(0, 6).data(), 5) == 0);
    assert(panel::check_read_discrete(make_fc02(0, 1).data(), 5) == 0);
    assert(panel::check_read_discrete(make_fc02(6, 1).data(), 5) == 0x02);
    assert(panel::check_read_discrete(make_fc02(5, 2).data(), 5) == 0x02);
    assert(panel::check_read_discrete(make_fc02(0, 8).data(), 5) == 0x02);
    assert(panel::check_read_discrete(make_fc02(0, 6).data(), 4) == 0);

    assert(run_fc06(regs.holding, 0, 5) == 0);
    assert(regs.holding.enabled[0] == 1);

    assert(run_fc06(regs.holding, panel::holding_color_reg(0), 7) == 0);
    assert(regs.holding.color[0] == 7);
    assert(run_fc06(regs.holding, panel::holding_color_reg(0), 5) == 0);
    assert(regs.holding.color[0] == 5);
    std::vector<uint8_t> bad_color = make_fc06(panel::holding_color_reg(0), 8);
    uint16_t orig = 0;
    assert(panel::prepare_write_single(bad_color.data(), 5, orig) == 0x03);

    assert(panel::prepare_write_single(make_fc06(12, 1).data(), 5, orig) == 0x02);
    assert(panel::prepare_write_single(make_fc06(32, 1).data(), 5, orig) == 0x02);
    assert(panel::prepare_write_single(make_fc06(224, 1).data(), 5, orig) == 0x02);
    assert(panel::prepare_write_single(make_fc06(300, 1).data(), 5, orig) == 0x02);

    const std::string cyr = "Тест";
    const panel::LabelRegs packed = panel::label_pack(cyr);
    std::vector<uint16_t> full(packed.data.begin(), packed.data.end());
    assert(run_fc16_label(regs.holding, 0, full) == 0);
    char lbl[panel::kLabelByteLen + 1];
    assert(panel::label_regs_to_cstr(regs.holding.label[0], lbl) == cyr.size());
    assert(std::strcmp(lbl, cyr.c_str()) == 0);
    assert(std::string(lbl) == cyr);

    const std::string long_label = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345";
    assert(long_label.size() == panel::kLabelByteLen);
    const panel::LabelRegs long_packed = panel::label_pack(long_label);
    std::vector<uint16_t> long_regs(long_packed.data.begin(), long_packed.data.end());
    assert(run_fc16_label(regs.holding, 0, long_regs) == 0);

    const std::vector<uint16_t> partial =
        bytes_to_regs(reinterpret_cast<const uint8_t*>("OK"), 2);
    assert(run_fc16_label(regs.holding, 0, partial) == 0);
    panel::label_regs_to_cstr(regs.holding.label[0], lbl);
    assert(std::string(lbl) == "OK");
    for (size_t i = 2; i < panel::kLabelRegCount; ++i) {
        assert(regs.holding.label[0][i] == 0);
    }

    std::vector<uint16_t> high_byte{0x4141};
    assert(run_fc16_label(regs.holding, 0, high_byte) == 0);
    assert((regs.holding.label[0][0] & 0xFF) == 0x41);

    std::vector<uint16_t> invalid{0x00FF};
    const uint16_t start_lbl = panel::holding_label_reg(0, 0);
    std::vector<uint8_t> bad_utf = make_fc16(start_lbl, invalid);
    bad_utf.resize(panel::kLabelWritePduLen);
    uint16_t blen = 8;
    uint16_t oqty = 0;
    const auto pdu_before = bad_utf;
    uint16_t hold_before[panel::kLabelRegCount];
    std::memcpy(hold_before, regs.holding.label[0], sizeof(hold_before));
    assert(panel::prepare_write_label(bad_utf.data(), blen, oqty) == 0x03);
    assert(blen == 8);
    assert(bad_utf == pdu_before);
    assert(std::memcmp(regs.holding.label[0], hold_before, sizeof(hold_before)) == 0);

    std::vector<uint16_t> with_nul = {0x0041, 0x0042, 0x0000, 0x0058};
    assert(run_fc16_label(regs.holding, 1, with_nul) == 0);
    assert(panel::label_regs_to_cstr(regs.holding.label[1], lbl) == 2);
    assert(regs.holding.label[1][3] == 0);

    uint16_t rlen = 0;
    uint16_t rq = 0;
    std::vector<uint8_t> fc16_enabled = make_fc16(panel::holding_enabled_reg(0), {1});
    fc16_enabled.resize(panel::kLabelWritePduLen);
    rlen = 8;
    assert(panel::prepare_write_label(fc16_enabled.data(), rlen, rq) == 0x02);
    assert(run_fc16_label(regs.holding, 0,
                          bytes_to_regs(reinterpret_cast<const uint8_t*>("x"), 1)) == 0);
    std::vector<uint8_t> fc16_reserved = make_fc16(12, {1});
    fc16_reserved.resize(panel::kLabelWritePduLen);
    rlen = 8;
    assert(panel::prepare_write_label(fc16_reserved.data(), rlen, rq) == 0x02);

    std::vector<uint8_t> fc16_224 = make_fc16(224, {1});
    fc16_224.resize(panel::kLabelWritePduLen);
    rlen = 8;
    assert(panel::prepare_write_label(fc16_224.data(), rlen, rq) == 0x02);

    std::vector<uint8_t> fc16_off = make_fc16(panel::holding_label_reg(0, 1), {0x0041});
    fc16_off.resize(panel::kLabelWritePduLen);
    rlen = 8;
    assert(panel::prepare_write_label(fc16_off.data(), rlen, rq) == 0x03);

    std::vector<uint16_t> two_regs{0x0041, 0x0042};
    std::vector<uint8_t> fc16_trunc = make_fc16(start_lbl, two_regs);
    rlen = static_cast<uint16_t>(fc16_trunc.size() - 1);
    assert(rlen < 6 + two_regs.size() * 2);
    rq = 0;
    assert(panel::prepare_write_label(fc16_trunc.data(), rlen, rq) == 0x03);
    assert(rq == 0);

    std::vector<uint16_t> too_many(panel::kLabelRegCount + 1, 0x0041);
    std::vector<uint8_t> fc16_many = make_fc16(start_lbl, too_many);
    rlen = static_cast<uint16_t>(fc16_many.size());
    fc16_many.resize(panel::kLabelWritePduLen);
    assert(panel::prepare_write_label(fc16_many.data(), rlen, rq) == 0x03);

    std::vector<uint16_t> ack_vals = {0x0041};
    std::vector<uint8_t> ack_pdu = make_fc16(start_lbl, ack_vals);
    ack_pdu.resize(panel::kLabelWritePduLen);
    uint16_t ack_len = 8;
    uint16_t ack_orig = 0;
    assert(panel::prepare_write_label(ack_pdu.data(), ack_len, ack_orig) == 0);
    assert(ack_orig == 1);
    panel::restore_write_multi_qty(ack_pdu.data(), ack_orig);
    assert(read_u16_be(ack_pdu.data() + 3) == 1);

    assert(panel::holding_dirty_bits(0, 1) == (panel::kDirtyEnabled << 0));
    assert(panel::holding_dirty_bits(panel::holding_color_reg(1), 1) ==
           (panel::kDirtyColor << 1));
    assert(panel::holding_dirty_bits(panel::holding_label_reg(2, 0), panel::kLabelRegCount) ==
           (panel::kDirtyLabel << 2));
    assert(panel::holding_dirty_bits(0, 12) ==
           ((((1u << panel::kButtonCount) - 1u) << 0) |
            (((1u << panel::kButtonCount) - 1u) << 8)));
    assert(panel::holding_dirty_bits(12, 20) == 0u);
    assert(panel::holding_dirty_bits(224, 1) == 0u);
    assert(panel::holding_dirty_bits(1000, 5) == 0u);
    assert(panel::holding_dirty_bits(5, 0) == 0u);

    return 0;
}