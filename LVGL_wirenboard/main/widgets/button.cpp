#include "widgets/button.hpp"

#include "modbus_device.hpp"
#include "modbus_map.h"
#include "palette.h"
#include "utf8_label.h"

LV_FONT_DECLARE(lv_font_panel_ui_20);

#include <cassert>
#include <mutex>

#if defined(ESP_PLATFORM)
#include "esp_system.h"
#define BUTTON_ASSERT(c) configASSERT(c)
#else
#define BUTTON_ASSERT(c) assert(c)
#endif

Button::Button(panel::Registers& regs, size_t index) : regs_(regs), index_(index) {
    BUTTON_ASSERT(index < panel::kButtonCount);
}

void Button::create(lv_obj_t* parent, const int32_t x, const int32_t y, const int32_t w,
                    const int32_t h) {
    obj_ = lv_button_create(parent);
    lv_obj_set_size(obj_, w, h);
    lv_obj_set_pos(obj_, x, y);
    lv_obj_add_event_cb(obj_, on_clicked, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(obj_, on_press_state, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(obj_, on_press_state, LV_EVENT_RELEASED, this);
    lv_obj_add_event_cb(obj_, on_press_state, LV_EVENT_PRESS_LOST, this);

    label_ = lv_label_create(obj_);
    lv_obj_center(label_);
    lv_label_set_long_mode(label_, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_font(label_, &lv_font_panel_ui_20, 0);
}

void Button::on_press_state(lv_event_t* e) {
    auto* self = static_cast<Button*>(lv_event_get_user_data(e));
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        std::lock_guard lock(modbus_device::reg_mutex);
        if (self->regs_.holding.enabled[self->index_] != 0) {
            panel::set_bit(self->regs_.discrete, self->index_, true);
        }
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        std::lock_guard lock(modbus_device::reg_mutex);
        panel::set_bit(self->regs_.discrete, self->index_, false);
    }
}

void Button::on_clicked(lv_event_t* e) {
    auto* self = static_cast<Button*>(lv_event_get_user_data(e));
    std::lock_guard lock(modbus_device::reg_mutex);
    if (self->regs_.holding.enabled[self->index_] == 0) {
        return;
    }
    self->regs_.input.click_count[self->index_] =
        static_cast<uint16_t>(self->regs_.input.click_count[self->index_] + 1);
}

void Button::apply(const uint32_t dirty) {
    const uint32_t en_bit = panel::kDirtyEnabled << index_;
    const uint32_t col_bit = panel::kDirtyColor << index_;
    const uint32_t lbl_bit = panel::kDirtyLabel << index_;
    const uint32_t relevant = dirty & (en_bit | col_bit | lbl_bit);
    if (relevant == 0) {
        return;
    }

    bool enabled = false;
    uint16_t color = 0;
    char text[panel::kLabelByteLen + 1]{};
    const bool want_en = (relevant & en_bit) != 0;
    const bool want_col = (relevant & col_bit) != 0;
    const bool want_lbl = (relevant & lbl_bit) != 0;

    {
        std::lock_guard lock(modbus_device::reg_mutex);
        if (want_en) {
            enabled = regs_.holding.enabled[index_] != 0;
        }
        if (want_col) {
            color = regs_.holding.color[index_];
        }
        if (want_lbl) {
            panel::label_regs_to_cstr(regs_.holding.label[index_], text);
        }
    }

    if (want_lbl) {
        lv_label_set_text(label_, text);
        lv_obj_center(label_);
        lv_obj_invalidate(obj_);
    }

    if (want_col) {
        const uint8_t pal_idx = static_cast<uint8_t>(color % panel::kPaletteCount);
        const auto& p = panel::kPalette[pal_idx];
        lv_obj_set_style_bg_color(obj_, lv_color_hex((p.r << 16) | (p.g << 8) | p.b), 0);
        lv_obj_invalidate(obj_);
    }

    if (want_en) {
        if (enabled) {
            lv_obj_clear_state(obj_, LV_STATE_DISABLED);
            lv_obj_set_style_opa(obj_, LV_OPA_COVER, 0);
        } else {
            lv_obj_add_state(obj_, LV_STATE_DISABLED);
            lv_obj_set_style_opa(obj_, LV_OPA_40, 0);
        }
        lv_obj_invalidate(obj_);
    }
}