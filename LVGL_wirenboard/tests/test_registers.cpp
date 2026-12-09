#include "mb/bits.h"
#include "mb/reg_lock.h"
#include "mb/utf8_label.h"
#include "test_model.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>

int run_registers_tests() {
    panel::TestModel model;
    model.init(0xAABBCCDDu);

    for (size_t i = 0; i < panel::kButtonCount; ++i) {
        panel::RegGuard guard;
        assert(model.buttons.get<panel::Enabled>(i) == 1);
        assert(model.buttons.get<panel::Color>(i) == static_cast<uint16_t>(i % panel::kColorCount));
        std::array<uint16_t, panel::kTextRegs> lbl = model.buttons.get<panel::Text>(i);
        char buf[65];
        const size_t len = panel::label_regs_to_cstr(lbl.data(), buf);
        const std::string expect = "Кнопка " + std::to_string(i + 1);
        assert(len == expect.size());
        assert(std::string(buf) == expect);
    }

    {
        panel::RegGuard guard;
        assert(model.info.get<panel::MapVersion>(0) == panel::kMapVersion);
        assert(model.info.get<panel::BootIdHi>(0) == static_cast<uint16_t>(0xAABBCCDDu >> 16));
        assert(model.info.get<panel::BootIdLo>(0) == static_cast<uint16_t>(0xAABBCCDDu & 0xFFFF));
    }

    uint8_t bits[2]{0xAA, 0x55};
    const uint8_t saved0 = bits[0];
    const uint8_t saved1 = bits[1];
    assert(!panel::get_bit(bits, 4));
    panel::set_bit(bits, 4, true);
    assert(panel::get_bit(bits, 4));
    assert(panel::get_bit(bits, 3) == ((saved0 >> 3) & 1));
    assert(panel::get_bit(bits, 5) == ((saved0 >> 5) & 1));
    assert(bits[1] == saved1);
    panel::set_bit(bits, 4, false);
    assert(bits[0] == saved0);

    panel::set_bit(bits, 9, true);
    assert(panel::get_bit(bits, 9));
    assert(bits[0] == saved0);
    assert(panel::get_bit(bits, 8) == ((saved1 >> 0) & 1));

    uint16_t full[panel::kTextRegs];
    std::memset(full, 0xFF, sizeof(full));
    for (size_t i = 0; i < panel::kTextRegs; ++i) {
        full[i] = static_cast<uint16_t>(0xAB00u | static_cast<uint16_t>('A' + (i % 26)));
    }
    char long_buf[65];
    const size_t long_len = panel::label_regs_to_cstr(full, long_buf);
    assert(long_len == panel::kTextRegs);
    assert(std::strlen(long_buf) == panel::kTextRegs);

    return 0;
}