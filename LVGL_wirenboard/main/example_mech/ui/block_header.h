#pragma once

#include "block_power_control.h"

#include "lvgl.h"

#include <cstdint>

namespace ui {

class BlockHeader {
public:
    void create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, const char* title,
                BlockPowerControl* power);
    void set_visible(bool visible);
    int32_t height() const { return height_; }

private:
    lv_obj_t* root_ = nullptr;
    int32_t height_ = 0;
};

} // namespace ui