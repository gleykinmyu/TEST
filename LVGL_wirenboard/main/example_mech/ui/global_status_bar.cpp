#include "global_status_bar.h"

#include "mech_layout.h"

LV_FONT_DECLARE(lv_font_panel_ui_20);

namespace ui {

GlobalStatusBar::GlobalStatusBar(panel::LabelBank<1>& status_bank)
    : status_label_(status_bank, 0) {}

void GlobalStatusBar::create(lv_obj_t* parent, const int32_t width, const int32_t y) {
    constexpr int32_t h = kStatusH;
    constexpr int32_t left_w = 210;
    constexpr int32_t right_w = 200;
    constexpr int32_t gap = 6;

    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, width, h);
    lv_obj_set_pos(root_, 0, y);
    lv_obj_set_style_radius(root_, 0, 0);
    lv_obj_set_style_pad_all(root_, 0, 0);
    lv_obj_set_style_border_width(root_, 0, 0);
    lv_obj_set_style_bg_color(root_, lv_color_hex(kScreenBg), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(root_, LV_SCROLLBAR_MODE_OFF);

    comm_.create(root_, left_w, h, 0);
    if (lv_obj_t* comm = lv_obj_get_child(root_, 0)) {
        lv_obj_clear_flag(comm, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(comm, LV_SCROLLBAR_MODE_OFF);
    }

    const int32_t mid_x = left_w + gap;
    const int32_t mid_w = width - left_w - right_w - gap * 2;
    status_label_.create(root_, mid_x, 0, mid_w, h);
    if (lv_obj_t* w = status_label_.widget()) {
        lv_obj_set_style_text_align(w, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_pad_top(w, 6, 0);
        lv_obj_set_style_pad_hor(w, 4, 0);
    }
    status_label_.update();

    error_label_ = lv_label_create(root_);
    lv_obj_set_pos(error_label_, width - right_w, 0);
    lv_obj_set_size(error_label_, right_w, h);
    lv_label_set_long_mode(error_label_, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_font(error_label_, &lv_font_panel_ui_20, 0);
    lv_obj_set_style_text_color(error_label_, lv_color_hex(0xFFCDD2), 0);
    lv_obj_set_style_text_align(error_label_, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_pad_top(error_label_, 6, 0);
    lv_obj_set_style_pad_right(error_label_, 8, 0);
    lv_label_set_text(error_label_, "");
    lv_obj_add_flag(error_label_, LV_OBJ_FLAG_HIDDEN);
}

bool GlobalStatusBar::sync_comm(const int64_t timeout_us) {
    return comm_.sync_state(timeout_us);
}

void GlobalStatusBar::update_status() {
    status_label_.update();
}

void GlobalStatusBar::set_error(const char* text) {
    const bool next_has = text != nullptr && text[0] != '\0';
    if (next_has == has_error_) {
        if (!next_has) {
            return;
        }
        if (error_label_ != nullptr && lv_strcmp(lv_label_get_text(error_label_), text) == 0) {
            return;
        }
    }
    has_error_ = next_has;
    error_dirty_ = true;
    if (error_label_ != nullptr) {
        if (next_has) {
            lv_label_set_text(error_label_, text);
            lv_obj_clear_flag(error_label_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_label_set_text(error_label_, "");
            lv_obj_add_flag(error_label_, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void GlobalStatusBar::clear_error() {
    set_error(nullptr);
}

bool GlobalStatusBar::dirty() const {
    return error_dirty_;
}

void GlobalStatusBar::mark_clean() {
    error_dirty_ = false;
}

} // namespace ui