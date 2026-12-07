#include "utf8_label.h"

#include <cassert>
#include <cstring>
#include <string>

int run_utf8_label_tests() {
    const std::string cyr = "Кнопка";
    auto regs = panel::label_pack(cyr);
    assert(panel::label_unpack(regs) == cyr);

    panel::LabelRegs empty{};
    assert(panel::label_unpack(empty).empty());

    uint8_t buf[panel::kLabelByteLen];
    std::memset(buf, 0, sizeof(buf));
    const char* short_s = "Hi";
    std::memcpy(buf, short_s, 2);
    std::string cur = "Кнопка 1 — длинная строка";
    const auto before = cur;
    assert(panel::label_apply_raw(cur, buf) == panel::LabelApplyResult::Ok);
    assert(cur == "Hi");

    std::memset(buf, 0, sizeof(buf));
    for (size_t i = 0; i < panel::kLabelByteLen; ++i) {
        buf[i] = static_cast<uint8_t>('A' + (i % 26));
    }
    assert(panel::label_apply_raw(cur, buf) == panel::LabelApplyResult::Ok);
    assert(cur.size() == panel::kLabelByteLen);

    std::memset(buf, 0xFF, sizeof(buf));
    buf[0] = 0xC3;
    buf[1] = 0x28;
    cur = before;
    assert(panel::label_apply_raw(cur, buf) == panel::LabelApplyResult::InvalidUtf8);
    assert(cur == before);
    return 0;
}