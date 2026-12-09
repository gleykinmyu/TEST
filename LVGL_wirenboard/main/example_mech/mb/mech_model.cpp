#include "mech_model.h"

#include "mb/utf8_label.h"
#include "ui/palette.h"
#include "ui/props.h"

#include <string>

namespace panel {

void MechModel::init(const uint32_t boot_id) {
#ifdef PANEL_REG_LOCK_TEST
    info.reset_for_test();
    buttons.reset_for_test();
    labels.reset_for_test();
    leds.reset_for_test();
#endif
    device_info_init(info, kMechMapVersion, boot_id);

    for (size_t i = 0; i < 4; ++i) {
        buttons.set<Enabled>(i, 1);
        buttons.set<Color>(i, static_cast<uint16_t>(i % kColorCount));
        const char* caption = (i == 0 || i == 2) ? "ВВЕРХ" : "ВНИЗ";
        const LabelRegs packed = label_pack(caption);
        buttons.set<Text>(i, packed.data);
    }

    labels.set<Color>(0, 3);
    labels.set<Color>(1, 1);
    labels.set<Text>(0, label_pack("Механизм 1").data);
    labels.set<Text>(1, label_pack("Механизм 2").data);

    for (size_t i = 0; i < 4; ++i) {
        leds.set<State>(i, 0);
        leds.set<Color>(i, (i % 2 == 0) ? static_cast<uint16_t>(7) : static_cast<uint16_t>(1));
    }
}

} // namespace panel