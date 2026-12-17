#pragma once

#include "lvgl.h"

#include <cstdint>

namespace ui {

class MotorLimitStatus {
public:
    void create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w);
    void update(uint16_t up_state, uint16_t down_state, uint16_t up_color, uint16_t down_color);
    void set_stale(bool stale);

private:
    lv_obj_t* label_ = nullptr;
};

} // namespace ui