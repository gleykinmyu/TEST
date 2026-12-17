#pragma once

#include "mb/reg_lock.h"
#include "ui/led/led_bank.h"
#include "ui/palette.h"
#include "ui/props.h"

#include "lvgl.h"

#include <cstddef>
#include <cstdint>

namespace ui {

void led_create_widget(lv_obj_t* parent, int32_t x, int32_t y, int32_t size, lv_obj_t** led_out);
void led_apply_visual(lv_obj_t* led, uint16_t color, uint16_t state);

template<class B>
class Led {
public:
    Led(B& bank, size_t index) : bank_(&bank), index_(index) {}

    lv_obj_t* widget() const { return obj_; }

    void create(lv_obj_t* parent, int32_t x, int32_t y, int32_t size) {
        led_create_widget(parent, x, y, size, &obj_);
    }

    void update() {
        uint16_t color = 0;
        uint16_t state = 0;
        {
            panel::RegGuard guard;
            color = bank_->template get<panel::Color>(index_);
            state = bank_->template get<panel::State>(index_);
        }
        led_apply_visual(obj_, color, state);
    }

private:
    B* bank_;
    size_t index_;
    lv_obj_t* obj_ = nullptr;
};

} // namespace ui