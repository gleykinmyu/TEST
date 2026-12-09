#include "ui/button.hpp"

#include "mb/utf8_label.h"
#include "ui/palette.h"

LV_FONT_DECLARE(lv_font_panel_ui_20);

#include <cassert>
#include <mutex>

Button::Button(const panel::ButtonView& view, const size_t index)
    : view_(view), index_(index) {
    assert(index < view.count);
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
        panel::button_press(self->view_, self->index_);
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        panel::button_release(self->view_, self->index_);
    }
}

void Button::on_clicked(lv_event_t* e) {
    auto* self = static_cast<Button*>(lv_event_get_user_data(e));
    panel::button_click(self->view_, self->index_);
}

void Button::apply(const panel::ButtonDirtySnapshot& dirty) {
    const uint32_t bit = 1u << index_;
    const bool want_en = (dirty.enabled & bit) != 0;
    const bool want_col = (dirty.color & bit) != 0;
    const bool want_lbl = (dirty.label & bit) != 0;
    if (!want_en && !want_col && !want_lbl) {
        return;
    }

    bool enabled = false;
    uint16_t color = 0;
    char text[panel::kTextByteLen + 1]{};

    {
        std::lock_guard lock(panel::reg_mutex);
        if (want_en) {
            enabled = view_.enabled[index_] != 0;
        }
        if (want_col) {
            color = view_.color[index_];
        }
        if (want_lbl) {
            panel::label_regs_to_cstr(view_.label[index_], text);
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

void Button::apply_all() {
    apply(panel::ButtonDirtySnapshot{(1u << index_), (1u << index_), (1u << index_)});
}