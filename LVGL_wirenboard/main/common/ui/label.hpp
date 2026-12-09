#pragma once

#include "mb/banks.h"

#include "lvgl.h"

#include <cstddef>
#include <cstdint>

class Label {
public:
    Label(const panel::LabelView& view, size_t index);

    template <size_t N>
    Label(panel::LabelBank<N>& bank, size_t index) : Label(bank.view(), index) {}

    void create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h);
    void apply(const panel::LabelDirtySnapshot& dirty);
    void apply_all();

private:
    panel::LabelView view_;
    size_t index_;
    lv_obj_t* obj_ = nullptr;
};