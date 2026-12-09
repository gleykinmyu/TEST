#pragma once

#include "mech_model.h"
#include "mech_card.h"

#include "lvgl.h"

#include <array>

namespace ui {

class MechScreen {
public:
    explicit MechScreen(panel::MechModel& model);

    void build(lv_obj_t* parent);
    void update();
    bool dirty() const;

private:
    panel::MechModel& model_;
    std::array<MechCard, 2> cards_;
};

} // namespace ui