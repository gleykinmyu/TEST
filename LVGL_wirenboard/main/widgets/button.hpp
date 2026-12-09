#pragma once

#include "registers.h"

#include "lvgl.h"

#include <cstddef>
#include <cstdint>

class Button {
public:
    Button(panel::Registers& regs, size_t index);
    void create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h);
    void apply(uint32_t dirty);

private:
    static void on_clicked(lv_event_t* e);
    static void on_press_state(lv_event_t* e);

    panel::Registers& regs_;
    size_t index_;
    lv_obj_t* obj_ = nullptr;
    lv_obj_t* label_ = nullptr;
};