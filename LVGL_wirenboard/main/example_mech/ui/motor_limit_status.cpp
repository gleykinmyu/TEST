#include "motor_limit_status.h"

#include "mech_layout.h"

LV_FONT_DECLARE(lv_font_panel_ui_20);

namespace ui {

void MotorLimitStatus::create(lv_obj_t* parent, const int32_t x, const int32_t y, const int32_t w) {
    label_ = lv_label_create(parent);
    lv_obj_set_size(label_, w, kLimitRowH);
    lv_obj_set_pos(label_, x, y);
    lv_obj_set_style_text_font(label_, &lv_font_panel_ui_20, 0);
    lv_obj_set_style_text_align(label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(label_, "");
}

void MotorLimitStatus::update(const uint16_t up_state, const uint16_t down_state,
                              const uint16_t up_color, const uint16_t down_color) {
    (void)up_color;
    (void)down_color;

    const bool up = up_state != 0;
    const bool down = down_state != 0;

    lv_obj_set_style_text_color(label_, lv_color_hex(0xE0E0E0), 0);

    if (!up && !down) {
        lv_label_set_text(label_, "");
        return;
    }

    if (up && down) {
        lv_label_set_text(label_, "ВЕРХ/НИЗ");
        lv_obj_set_style_text_color(label_, lv_color_hex(kLimitErrorColor), 0);
        return;
    }

    if (up) {
        lv_label_set_text(label_, "ВЕРХ");
        lv_obj_set_style_text_color(label_, lv_color_hex(kLimitWarnColor), 0);
        return;
    }

    lv_label_set_text(label_, "НИЗ");
    lv_obj_set_style_text_color(label_, lv_color_hex(kLimitWarnColor), 0);
}

void MotorLimitStatus::set_stale(const bool stale) {
    if (label_ == nullptr) {
        return;
    }
    lv_obj_set_style_opa(label_, stale ? LV_OPA_50 : LV_OPA_COVER, 0);
}

} // namespace ui