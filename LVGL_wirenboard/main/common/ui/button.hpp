#pragma once

#include "mb/banks.h"

#include "lvgl.h"

#include <cstddef>
#include <cstdint>

class Button {
public:
    Button(const panel::ButtonView& view, size_t index);

    template <size_t N>
    Button(panel::ButtonBank<N>& bank, size_t index) : Button(bank.view(), index) {}

    void create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h);
    void apply(const panel::ButtonDirtySnapshot& dirty);
    void apply_all();

private:
    static void on_clicked(lv_event_t* e);
    static void on_press_state(lv_event_t* e);

    panel::ButtonView view_;
    size_t index_;
    lv_obj_t* obj_ = nullptr;
    lv_obj_t* label_ = nullptr;
};