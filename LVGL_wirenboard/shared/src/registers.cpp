#include "registers.h"

#include "palette.h"
#include "utf8_label.h"

#include <cstring>
#include <string>

namespace panel {

void registers_init(Registers& r, uint32_t boot_id) {
    std::memset(&r, 0, sizeof(r));
    for (size_t i = 0; i < kButtonCount; ++i) {
        r.holding.enabled[i] = 1;
        r.holding.color[i] = static_cast<uint16_t>(i % kPaletteCount);
        const std::string text = "Кнопка " + std::to_string(i + 1);
        const LabelRegs packed = label_pack(text);
        for (size_t j = 0; j < kLabelRegCount; ++j) {
            r.holding.label[i][j] = packed.data[j];
        }
    }
    r.input.map_version = kMapVersion;
    r.input.boot_id_hi = static_cast<uint16_t>(boot_id >> 16);
    r.input.boot_id_lo = static_cast<uint16_t>(boot_id & 0xFFFF);
}

} // namespace panel