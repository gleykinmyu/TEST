#include "palette.h"
#include "registers.h"
#include "utf8_label.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>

int run_registers_tests() {
    panel::Registers r{};
    constexpr uint32_t boot = 0xAABBCCDDu;
    panel::registers_init(r, boot);

    for (size_t i = 0; i < panel::kButtonCount; ++i) {
        assert(r.holding.enabled[i] == 1);
        assert(r.holding.color[i] == static_cast<uint16_t>(i % panel::kPaletteCount));
        char buf[panel::kLabelByteLen + 1];
        const size_t len =
            panel::label_regs_to_cstr(r.holding.label[i], buf);
        const std::string expect = "Кнопка " + std::to_string(i + 1);
        assert(len == expect.size());
        assert(std::string(buf) == expect);
    }
    for (size_t i = 0; i < 20; ++i) {
        assert(r.holding.reserved[i] == 0);
    }
    assert(r.holding.legacy_tail == 0);
    assert(r.input.map_version == panel::kMapVersion);
    assert(r.input.boot_id_hi == static_cast<uint16_t>(boot >> 16));
    assert(r.input.boot_id_lo == static_cast<uint16_t>(boot & 0xFFFF));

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

    uint16_t full[panel::kLabelRegCount];
    std::memset(full, 0xFF, sizeof(full));
    for (size_t i = 0; i < panel::kLabelRegCount; ++i) {
        full[i] = static_cast<uint16_t>(0xAB00u | static_cast<uint16_t>('A' + (i % 26)));
    }
    char long_buf[panel::kLabelByteLen + 1];
    const size_t long_len = panel::label_regs_to_cstr(full, long_buf);
    assert(long_len == panel::kLabelRegCount);
    assert(std::strlen(long_buf) == panel::kLabelRegCount);

    return 0;
}