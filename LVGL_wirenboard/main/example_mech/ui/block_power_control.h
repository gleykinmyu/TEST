#pragma once

#include "mech_model.h"
#include "ui/button/button.h"
#include "ui/led/led.h"

#include "lvgl.h"

#include <cstddef>
#include <cstdint>

namespace ui {

class BlockPowerControl {
public:
    BlockPowerControl(panel::MechModel& model, size_t block_index);

    void create(lv_obj_t* parent, int32_t x, int32_t y);
    void update();
    void set_stale(bool stale);

private:
    panel::MechModel& model_;
    size_t block_;
    lv_obj_t* root_ = nullptr;
    Led<panel::LedBank<panel::kLedCount>> power_led_;
    Button<panel::ButtonBank<panel::kButtonCount>> on_;
    Button<panel::ButtonBank<panel::kButtonCount>> off_;
    bool stale_ = false;

    void apply_stale_opa() const;
};

} // namespace ui