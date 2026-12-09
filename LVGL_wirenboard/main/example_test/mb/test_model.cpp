#include "test_model.h"

#include "mb/utf8_label.h"

#include <string>

namespace panel {

void TestModel::init(const uint32_t boot_id) {
#ifdef PANEL_REG_LOCK_TEST
    info.reset_for_test();
    buttons.reset_for_test();
#endif
    device_info_init(info, kMapVersion, boot_id);
    for (size_t i = 0; i < kButtonCount; ++i) {
        buttons.set<Enabled>(i, 1);
        buttons.set<Color>(i, static_cast<uint16_t>(i % kColorCount));
        const std::string text = "Кнопка " + std::to_string(i + 1);
        const LabelRegs packed = label_pack(text);
        buttons.set<Text>(i, packed.data);
    }
}

} // namespace panel