#include "mech_model.h"

#include "mb/utf8_label.h"
#include "ui/props.h"

namespace panel {

void MechModel::init(const uint32_t boot_id) {
#ifdef PANEL_REG_LOCK_TEST
    info.reset_for_test();
    buttons.reset_for_test();
    leds.reset_for_test();
    status.reset_for_test();
#endif
    device_info_init(info, kMechMapVersion, boot_id);

    status.set<Color>(0, 0);
    status.set<Text>(0, label_pack("").data);

    const LabelRegs up_glyph = label_pack("^");
    const LabelRegs down_glyph = label_pack("v");
    const LabelRegs power_on = label_pack("ВКЛ");
    const LabelRegs power_off = label_pack("ВЫКЛ");

    for (size_t motor = 0; motor < kMotorCount; ++motor) {
        const size_t up = motor_up_btn(motor);
        const size_t down = motor_down_btn(motor);
        buttons.set<Enabled>(up, 1);
        buttons.set<Enabled>(down, 1);
        buttons.set<Color>(up, 0);
        buttons.set<Color>(down, 0);
        buttons.set<Text>(up, up_glyph.data);
        buttons.set<Text>(down, down_glyph.data);
    }

    for (size_t block = 0; block < kBlockCount; ++block) {
        const size_t on = block_on_btn(block);
        const size_t off = block_off_btn(block);
        buttons.set<Enabled>(on, 1);
        buttons.set<Enabled>(off, 1);
        buttons.set<Color>(on, 0);
        buttons.set<Color>(off, 0);
        buttons.set<Text>(on, power_on.data);
        buttons.set<Text>(off, power_off.data);
    }

    for (size_t i = 0; i < kLimitLedCount; ++i) {
        leds.set<State>(i, 0);
        leds.set<Color>(i, 0);
    }
    for (size_t block = 0; block < kBlockCount; ++block) {
        const size_t idx = block_power_led(block);
        leds.set<State>(idx, 0);
        leds.set<Color>(idx, 1);
    }
}

} // namespace panel