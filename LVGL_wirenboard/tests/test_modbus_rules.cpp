#include "mb/mb_areas.h"
#include "mb/reg_lock.h"
#include "mb/utf8_label.h"
#include "mb_registrar.h"
#include "test_model.h"
#include "ui/palette.h"
#include "ui/props.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr uint16_t holding_enabled_reg(size_t button) {
    return static_cast<uint16_t>(panel::kHoldEnabledBase + button);
}
constexpr uint16_t holding_color_reg(size_t button) {
    return static_cast<uint16_t>(panel::kHoldColorBase + button);
}
constexpr uint16_t holding_label_reg(size_t button, size_t byte_index = 0) {
    return static_cast<uint16_t>(panel::kHoldLabelBase + button * panel::kHoldLabelStride +
                                 byte_index);
}

uint16_t* test_model_holding_mem(panel::TestRegistrar& r) {
    for (const panel::AreaSpec& s : r.all_specs()) {
        if (s.type == panel::AreaType::Holding && s.start == panel::kHoldEnabledBase) {
            return static_cast<uint16_t*>(s.mem);
        }
    }
    return nullptr;
}

uint16_t read_u16_be(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

void write_u16_be(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v >> 8);
    p[1] = static_cast<uint8_t>(v & 0xFF);
}

uint16_t& holding_reg_at(uint16_t* mem, uint16_t pdu_addr) {
    return mem[pdu_addr];
}

void mbc_like_holding_write(uint16_t* mem, uint16_t start_addr, const uint8_t* pdu_values,
                            uint16_t qty) {
    for (uint16_t i = 0; i < qty; ++i) {
        const uint16_t v = read_u16_be(pdu_values + i * 2);
        holding_reg_at(mem, static_cast<uint16_t>(start_addr + i)) = v;
    }
}

void mbc_like_fc06(uint16_t* mem, uint8_t* pdu) {
    const uint16_t reg = read_u16_be(pdu + 1);
    const uint16_t v = read_u16_be(pdu + 3);
    holding_reg_at(mem, reg) = v;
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

void apply_fc06(panel::TestRegistrar& mb, uint16_t* mem, uint16_t addr, uint16_t value) {
    std::vector<uint8_t> pdu = {0x06, static_cast<uint8_t>(addr >> 8),
                                static_cast<uint8_t>(addr & 0xFF),
                                static_cast<uint8_t>(value >> 8),
                                static_cast<uint8_t>(value & 0xFF)};
    mbc_like_fc06(mem, pdu.data());
    assert(mb.table().route_holding_write(addr, 1));
}

void apply_fc16_label(panel::TestRegistrar& reg, uint16_t* mem, size_t btn,
                      const std::vector<uint16_t>& values) {
    const uint16_t start = holding_label_reg(btn, 0);
    std::vector<uint8_t> pdu = make_fc16(start, values);
    const uint16_t len = static_cast<uint16_t>(pdu.size());
    assert(panel::check_fc16_frame(pdu.data(), len) == 0);
    mbc_like_holding_write(mem, start, pdu.data() + 6, static_cast<uint16_t>(values.size()));
    assert(reg.table().route_holding_write(start, panel::kTextRegs));
}

} // namespace

int run_modbus_rules_tests() {
    panel::TestRegistrar mb_reg;
    mb_reg.reset();
    panel::TestModel model;
    model.init(0x12345678u);
    assert(model.register_mb(mb_reg));
    uint16_t* const mem = test_model_holding_mem(mb_reg);
    assert(mem != nullptr);
    panel::AreaTable& areas = mb_reg.table();

    assert(areas.check_discrete_read(0, 0) == 0x03);
    assert(areas.check_discrete_read(0, 126) == 0x03);
    assert(areas.check_discrete_read(0, 6) == 0);
    assert(areas.check_discrete_read(6, 1) == 0x02);
    assert(areas.check_discrete_read(5, 2) == 0x02);
    assert(areas.check_discrete_read(0, 8) == 0x02);

    apply_fc06(mb_reg, mem, holding_enabled_reg(0), 5);
    assert(mem[holding_enabled_reg(0)] == 5);

    apply_fc06(mb_reg, mem, holding_color_reg(0), 7);
    assert(mem[holding_color_reg(0)] == 7);

    const std::string cyr = "Тест";
    const panel::LabelRegs packed = panel::label_pack(cyr);
    std::vector<uint16_t> full(packed.data.begin(), packed.data.end());
    apply_fc16_label(mb_reg, mem, 0, full);
    {
        panel::RegGuard guard;
        std::array<uint16_t, panel::kTextRegs> regs = model.buttons.get<panel::Text>(0);
        char lbl[65];
        assert(panel::label_regs_to_cstr(regs.data(), lbl) == cyr.size());
        assert(std::strcmp(lbl, cyr.c_str()) == 0);
    }

    const std::vector<uint16_t> partial =
        {static_cast<uint16_t>('O'), static_cast<uint16_t>('K')};
    apply_fc16_label(mb_reg, mem, 0, partial);
    {
        panel::RegGuard guard;
        std::array<uint16_t, panel::kTextRegs> regs = model.buttons.get<panel::Text>(0);
        assert(regs[0] == static_cast<uint16_t>('O'));
        assert(regs[1] == static_cast<uint16_t>('K'));
    }

    model.buttons.dirty().take([](size_t) {});
    apply_fc06(mb_reg, mem, holding_enabled_reg(0), 1);
    std::vector<size_t> touched;
    model.buttons.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 1 && touched[0] == 0);

    model.buttons.dirty().take([](size_t) {});
    apply_fc06(mb_reg, mem, holding_color_reg(1), 2);
    touched.clear();
    model.buttons.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 1 && touched[0] == 1);

    model.buttons.dirty().take([](size_t) {});
    apply_fc16_label(mb_reg, mem, 2, partial);
    touched.clear();
    model.buttons.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 1 && touched[0] == 2);

    return 0;
}