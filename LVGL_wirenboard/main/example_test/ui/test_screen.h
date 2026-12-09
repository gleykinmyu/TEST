#pragma once

#include "test_model.h"
#include "ui/button/button.h"

#include "lvgl.h"

#include <array>
#include <cstddef>

namespace ui {

class TestScreen {
public:
    explicit TestScreen(panel::TestModel& model);

    void build(lv_obj_t* parent);
    void update();
    bool dirty() const;

private:
    panel::TestModel& model_;
    std::array<Button<panel::ButtonBank<panel::kButtonCount>>, panel::kButtonCount> buttons_;
};

} // namespace ui