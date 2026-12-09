#include "mb/esp_pdu_check.h"
#include "mb/reg_lock.h"
#include "mb/register_access.h"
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

uint16_t read_u16_be(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

void write_u16_be(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v >> 8);
    p[1] = static_cast<uint8_t>(v & 0xFF);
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

void apply_fc06(panel::TestRegistrar& mb, uint16_t addr, uint16_t value) {
    uint16_t v = value;
    assert(mb.access().holding(addr, 1, &v, panel::Access::Write) == panel::Result::Ok);
    assert(v == value);
}

void apply_fc16_label(panel::TestRegistrar& reg, size_t btn, const std::vector<uint16_t>& values) {
    const uint16_t start = holding_label_reg(btn, 0);
    std::vector<uint8_t> pdu = make_fc16(start, values);
    const uint16_t len = static_cast<uint16_t>(pdu.size());
    assert(panel::esp_check_fc16_pdu(pdu.data(), len) == 0);
    std::vector<uint16_t> mutable_vals = values;
    assert(reg.access().holding(start, static_cast<uint16_t>(mutable_vals.size()),
                                mutable_vals.data(), panel::Access::Write) ==
           panel::Result::Ok);
}

} // namespace

int run_modbus_rules_tests() {
    panel::TestRegistrar mb_reg;
    mb_reg.reset();
    panel::TestModel model;
    model.init(0x12345678u);
    assert(model.register_mb(mb_reg));
    const panel::AreaTable& areas = mb_reg.table();

    assert(areas.find(panel::AreaType::Discrete, 0, 0) == nullptr);
    assert(areas.find(panel::AreaType::Discrete, 0, 6) != nullptr);
    assert(areas.find(panel::AreaType::Discrete, 6, 1) == nullptr);
    assert(areas.find(panel::AreaType::Discrete, 5, 2) == nullptr);
    assert(areas.find(panel::AreaType::Discrete, 0, 8) == nullptr);

    apply_fc06(mb_reg, holding_enabled_reg(0), 5);
    {
        panel::RegGuard guard;
        assert(model.buttons.get<panel::Enabled>(0) == 5);
    }

    apply_fc06(mb_reg, holding_color_reg(0), 7);
    {
        panel::RegGuard guard;
        assert(model.buttons.get<panel::Color>(0) == 7);
    }

    const std::string cyr = "Тест";
    const panel::LabelRegs packed = panel::label_pack(cyr);
    std::vector<uint16_t> full(packed.data.begin(), packed.data.end());
    apply_fc16_label(mb_reg, 0, full);
    {
        panel::RegGuard guard;
        std::array<uint16_t, panel::kTextRegs> regs = model.buttons.get<panel::Text>(0);
        char lbl[65];
        assert(panel::label_regs_to_cstr(regs.data(), lbl) == cyr.size());
        assert(std::strcmp(lbl, cyr.c_str()) == 0);
    }

    const std::vector<uint16_t> partial =
        {static_cast<uint16_t>('O'), static_cast<uint16_t>('K')};
    apply_fc16_label(mb_reg, 0, partial);
    {
        panel::RegGuard guard;
        std::array<uint16_t, panel::kTextRegs> regs = model.buttons.get<panel::Text>(0);
        assert(regs[0] == static_cast<uint16_t>('O'));
        assert(regs[1] == static_cast<uint16_t>('K'));
    }

    model.buttons.dirty().take([](size_t) {});
    apply_fc06(mb_reg, holding_enabled_reg(0), 1);
    std::vector<size_t> touched;
    model.buttons.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 1 && touched[0] == 0);

    model.buttons.dirty().take([](size_t) {});
    apply_fc06(mb_reg, holding_color_reg(1), 2);
    touched.clear();
    model.buttons.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 1 && touched[0] == 1);

    model.buttons.dirty().take([](size_t) {});
    apply_fc16_label(mb_reg, 2, partial);
    touched.clear();
    model.buttons.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 1 && touched[0] == 2);

    return 0;
}