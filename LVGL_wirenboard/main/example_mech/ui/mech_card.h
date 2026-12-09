#pragma once

#include "mech_model.h"
#include "ui/button/button.h"
#include "ui/label/label.h"
#include "ui/led/led.h"

#include "lvgl.h"

#include <cstddef>
#include <cstdint>

namespace ui {

class MechCard {
public:
    MechCard(panel::MechModel& model, uint8_t title_idx, uint8_t up_idx, uint8_t down_idx,
             uint8_t led_up_idx, uint8_t led_down_idx);

    void create(lv_obj_t* parent, int32_t x, int32_t y, int32_t card_w, int32_t card_h);

    Label<panel::LabelBank<2>>& title() { return title_; }
    Button<panel::ButtonBank<4>>& button(size_t k) { return k == 0 ? up_ : down_; }
    Led<panel::LedBank<4>>& led(size_t k) { return k == 0 ? led_up_ : led_down_; }

private:
    Label<panel::LabelBank<2>> title_;
    Button<panel::ButtonBank<4>> up_;
    Button<panel::ButtonBank<4>> down_;
    Led<panel::LedBank<4>> led_up_;
    Led<panel::LedBank<4>> led_down_;
};

} // namespace ui
