#pragma once

#include "mb/reg_lock.h"
#include "mb/utf8_label.h"
#include "ui/button/button_bank.h"
#include "ui/palette.h"
#include "ui/props.h"

#include "lvgl.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace ui {

void button_create_widgets(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h,
                           lv_obj_t** btn_out, lv_obj_t** label_out);
void button_apply_visual(lv_obj_t* btn, lv_obj_t* label, bool enabled, uint16_t color,
                         const char* text);

template<class B>
class Button {
public:
    Button(B& bank, size_t index) : bank_(&bank), index_(index) {}

    void create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h) {
        button_create_widgets(parent, x, y, w, h, &btn_, &label_);
        lv_obj_add_event_cb(btn_, on_event, LV_EVENT_ALL, this);
    }

    lv_obj_t* widget() const { return btn_; }

    void update() {
        bool enabled = false;
        uint16_t color = 0;
        char text[panel::kTextByteLen + 1]{};
        std::array<uint16_t, panel::kTextRegs> regs{};

        {
            panel::RegGuard guard;
            enabled = bank_->template get<panel::Enabled>(index_) != 0;
            color = bank_->template get<panel::Color>(index_);
            regs = bank_->template get<panel::Text>(index_);
            if (!enabled && bank_->template get<panel::Pressed>(index_)) {
                bank_->template set<panel::Pressed>(index_, false);
            }
        }
        panel::label_regs_to_display(regs.data(), panel::kTextRegs, text, sizeof text);

        button_apply_visual(btn_, label_, enabled, color, text);
    }

private:
    static void on_event(lv_event_t* e) {
        auto* self = static_cast<Button*>(lv_event_get_user_data(e));
        const lv_event_code_t code = lv_event_get_code(e);
        if (code == LV_EVENT_PRESSED) {
            panel::RegGuard guard;
            if (self->bank_->template get<panel::Enabled>(self->index_) != 0) {
                self->bank_->template set<panel::Pressed>(self->index_, true);
            }
        } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
            panel::RegGuard guard;
            self->bank_->template set<panel::Pressed>(self->index_, false);
        } else if (code == LV_EVENT_CLICKED) {
            panel::RegGuard guard;
            if (self->bank_->template get<panel::Enabled>(self->index_) != 0) {
                const uint16_t cur = self->bank_->template get<panel::ClickCounter>(self->index_);
                self->bank_->template set<panel::ClickCounter>(
                    self->index_, static_cast<uint16_t>(cur + 1));
            }
        }
    }

    B* bank_;
    size_t index_;
    lv_obj_t* btn_ = nullptr;
    lv_obj_t* label_ = nullptr;
};

} // namespace ui