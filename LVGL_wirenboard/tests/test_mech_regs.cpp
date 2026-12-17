#include "mb/mb_areas.h"
#include "mb/reg_lock.h"
#include "mb/register_access.h"
#include "mb_registrar.h"
#include "mech_model.h"
#include "ui/button/button_bank.h"
#include "ui/label/label_bank.h"
#include "ui/led/led_bank.h"
#include "ui/props.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

int test_layout() {
    static_assert(panel::kButtonCount == 32);
    static_assert(panel::kLedCount == 27);
    static_assert(panel::ButtonBank<32>::kHoldingRegs == 1088);
    static_assert(panel::ButtonBank<32>::offset<panel::Enabled>() == 0);
    static_assert(panel::ButtonBank<32>::offset<panel::Color>() == 32);
    static_assert(panel::ButtonBank<32>::offset<panel::Text>() == 64);
    static_assert(panel::ButtonBank<32>::kInputRegs == 32);
    static_assert(panel::ButtonBank<32>::kDiscreteBits == 32);

    static_assert(panel::LedBank<27>::kHoldingRegs == 54);
    static_assert(panel::DeviceInfoBank::kInputRegs == 3);
    static_assert(panel::DeviceInfoBank::offset<panel::MapVersion>() == 0);
    static_assert(panel::LabelBank<1>::kHoldingRegs == 33);

    static_assert(panel::motor_up_btn(0) == 0);
    static_assert(panel::motor_down_btn(0) == 1);
    static_assert(panel::block_on_btn(0) == panel::kDirButtonCount);
    static_assert(panel::block_off_btn(0) == panel::kDirButtonCount + 1);
    static_assert(panel::block_power_led(0) == panel::kLimitLedCount);
    return 0;
}

int test_register_all_banks() {
    panel::TestRegistrar reg;
    reg.reset();
    panel::MechModel model;
    model.init(0x11223344u);
    assert(model.register_mb(reg));
    const auto& specs = reg.all_specs();
    assert(specs.size() == 6);

    bool header = false;
    bool buttons_h = false;
    bool buttons_i = false;
    bool buttons_d = false;
    bool status_h = false;
    bool leds = false;
    for (const panel::AreaSpec& s : specs) {
        if (s.type == panel::AreaType::Input && s.start == 0 && s.count == 3) {
            header = true;
        }
        if (s.type == panel::AreaType::Holding && s.start == 0 && s.count == 1088) {
            buttons_h = true;
        }
        if (s.type == panel::AreaType::Input && s.start == 100 && s.count == 32) {
            buttons_i = true;
        }
        if (s.type == panel::AreaType::Discrete && s.start == 0 && s.count == 32) {
            buttons_d = true;
        }
        if (s.type == panel::AreaType::Holding && s.start == 1089 && s.count == 33) {
            status_h = true;
        }
        if (s.type == panel::AreaType::Holding && s.start == 2000 && s.count == 54) {
            leds = true;
        }
    }
    assert(header && buttons_h && buttons_i && buttons_d && status_h && leds);
    assert(model.info.get<panel::MapVersion>(0) == panel::kMechMapVersion);
    return 0;
}

int test_raw_enabled_write() {
    panel::MechModel model;
    model.init(1);
    {
        panel::RegGuard guard;
        model.buttons.set<panel::Enabled>(0, 5);
        assert(model.buttons.get<panel::Enabled>(0) == 5);
    }
    return 0;
}

int test_dirty_routing() {
    panel::TestRegistrar reg;
    reg.reset();
    panel::ButtonBank<4> bank;
    assert(bank.register_mb(reg, 0, 100, 0));

    bank.dirty().take([](size_t) {});
    uint16_t zero = 0;
    assert(reg.access().holding(0, 1, &zero, panel::Access::Write) == panel::Result::Ok);
    assert(bank.dirty().any());
    std::vector<size_t> touched;
    bank.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 1 && touched[0] == 0);
    return 0;
}

int test_large_led_bank() {
    panel::LedBank<40> bank;
    panel::TestRegistrar reg;
    reg.reset();
    assert(bank.register_mb(reg, 3000));
    static_assert(panel::LedBank<40>::kHoldingRegs == 80);
    static_assert(panel::DirtyMask<40>::kWords == 2);

    bank.dirty().take([](size_t) {});
    uint16_t v = 0;
    assert(reg.access().holding(
               static_cast<uint16_t>(3000 + panel::LedBank<40>::offset<panel::State>() + 35), 1,
               &v, panel::Access::Write) == panel::Result::Ok);
    size_t hits = 0;
    bank.dirty().take([&](size_t i) {
        assert(i == 35);
        ++hits;
    });
    assert(hits == 1);
    return 0;
}

} // namespace

int run_mech_regs_tests() {
    assert(test_layout() == 0);
    assert(test_register_all_banks() == 0);
    assert(test_raw_enabled_write() == 0);
    assert(test_dirty_routing() == 0);
    assert(test_large_led_bank() == 0);
    return 0;
}