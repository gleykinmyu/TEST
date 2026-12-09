#pragma once

#include "mb/banks.h"

#include "lvgl.h"

#include <cstddef>
#include <cstdint>

class Led {
public:
    Led(const panel::LedView& view, size_t index);

    template <size_t N>
    Led(panel::LedBank<N>& bank, size_t index) : Led(bank.view(), index) {}

    void create(lv_obj_t* parent, int32_t x, int32_t y, int32_t size);
    void apply(const panel::LedDirtySnapshot& dirty);
    void apply_all();

private:
    panel::LedView view_;
    size_t index_;
    lv_obj_t* obj_ = nullptr;
};