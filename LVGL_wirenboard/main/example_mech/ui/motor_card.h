#pragma once

#include "block_power_control.h"
#include "mech_model.h"
#include "motor_limit_status.h"
#include "ui/button/button.h"

#include "lvgl.h"

#include <cstddef>
#include <cstdint>

namespace ui {

class MotorCard {
public:
    MotorCard(panel::MechModel& model, size_t motor_index, const char* name);

    void create(lv_obj_t* parent, int32_t x, int32_t y, int32_t card_w,
                BlockPowerControl* power_above = nullptr);
    void update();
    void set_stale(bool stale);

private:
    panel::MechModel& model_;
    size_t motor_;
    const char* name_;
    lv_obj_t* root_ = nullptr;
    lv_obj_t* name_label_ = nullptr;
    Button<panel::ButtonBank<panel::kButtonCount>> up_;
    Button<panel::ButtonBank<panel::kButtonCount>> down_;
    MotorLimitStatus limits_;
    bool stale_ = false;

    void apply_stale_opa() const;
};

} // namespace ui