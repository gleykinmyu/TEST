#pragma once

#include "test_model.h"
#include "ui/button/button.h"
#include "ui/lvgl_comm_indicator.hpp"

#include "lvgl.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace ui {

class TestScreen {
public:
    explicit TestScreen(panel::TestModel& model);

    void build(lv_obj_t* parent);
    void update();
    bool dirty() const;
    bool tick(int64_t timeout_us);

private:
    panel::TestModel& model_;
    CommIndicator comm_;
    std::array<Button<panel::ButtonBank<panel::kButtonCount>>, panel::kButtonCount> buttons_;
};

} // namespace ui