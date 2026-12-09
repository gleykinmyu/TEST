#include "mb/utf8_label.h"

#include <cassert>
#include <cstring>
#include <string>

int run_utf8_label_tests() {
    const std::string cyr = "Кнопка";
    const auto regs = panel::label_pack(cyr);
    char out[panel::kTextByteLen + 1]{};
    assert(panel::label_regs_to_cstr(regs.data.data(), out) == cyr.size());
    assert(std::string(out) == cyr);

    uint8_t buf[panel::kTextByteLen]{};
    std::memcpy(buf, "Hi", 2);
    assert(panel::utf8_valid(buf, panel::kTextByteLen));

    std::memset(buf, 0xFF, sizeof(buf));
    buf[0] = 0xC3;
    buf[1] = 0x28;
    assert(!panel::utf8_valid(buf, panel::kTextByteLen));

    const panel::LabelRegs empty{};
    assert(panel::label_regs_to_cstr(empty.data.data(), out) == 0);
    assert(out[0] == '\0');

    uint8_t tail3[panel::kTextByteLen]{};
    std::memset(tail3, 'A', 29);
    tail3[29] = 0xE2;
    tail3[30] = 0x82;
    assert(!panel::utf8_valid(tail3, panel::kTextByteLen));

    uint8_t tail4[panel::kTextByteLen]{};
    std::memset(tail4, 'B', 29);
    tail4[29] = 0xF0;
    tail4[30] = 0x9F;
    tail4[31] = 0x98;
    assert(!panel::utf8_valid(tail4, panel::kTextByteLen));

    panel::LabelRegs disp_regs = panel::label_pack(cyr);
    char disp[64]{};
    assert(panel::label_regs_to_display(disp_regs.data.data(), panel::kTextRegs, disp,
                                        sizeof(disp)) == cyr.size());
    assert(std::string(disp) == cyr);

    panel::LabelRegs bad{};
    bad.data[0] = 0xFF;
    char bad_out[8]{};
    assert(panel::label_regs_to_display(bad.data.data(), 1, bad_out, sizeof(bad_out)) == 1);
    assert(bad_out[0] == '?');

    char tiny[2]{};
    assert(panel::label_regs_to_display(disp_regs.data.data(), panel::kTextRegs, tiny,
                                        sizeof(tiny)) == 1);
    assert(tiny[0] == static_cast<char>(disp_regs.data[0] & 0xFF));
    assert(tiny[1] == '\0');
    return 0;
}