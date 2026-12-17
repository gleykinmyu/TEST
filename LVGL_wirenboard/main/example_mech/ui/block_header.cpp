#include "block_header.h"

#include "mech_layout.h"

LV_FONT_DECLARE(lv_font_panel_ui_20);

namespace ui {

void BlockHeader::create(lv_obj_t* parent, const int32_t x, const int32_t y, const int32_t w,
                         const char* title, BlockPowerControl* power) {
    const bool has_title = title != nullptr && title[0] != '\0';
    if (!has_title && power == nullptr) {
        root_ = nullptr;
        height_ = 0;
        return;
    }

    // One row: 48 with a title, 44 when only the power control remains.
    constexpr int32_t kWithTitleH = 48;
    constexpr int32_t kPowerOnlyH = 44;
    constexpr int32_t power_root_h = kPowerBtnH + 4;
    const int32_t h = has_title ? kWithTitleH : kPowerOnlyH;
    height_ = h;

    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, w, h);
    lv_obj_set_pos(root_, x, y);
    lv_obj_set_style_radius(root_, 0, 0);
    lv_obj_set_style_bg_color(root_, lv_color_hex(kScreenBg), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(root_, 0, 0);
    lv_obj_set_style_pad_all(root_, 0, 0);
    lv_obj_clear_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(root_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_flag(root_, LV_OBJ_FLAG_OVERFLOW_VISIBLE);

    if (has_title) {
        lv_obj_t* label = lv_label_create(root_);
        lv_obj_set_style_text_font(label, &lv_font_panel_ui_20, 0);
        lv_obj_set_style_text_color(label, lv_color_hex(0xF0F0F0), 0);
        lv_label_set_text(label, title);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);
    }

    if (power != nullptr) {
        constexpr int32_t power_w = kPowerLedSize + 8 + kPowerBtnW + 4 + kPowerBtnW;
        constexpr int32_t margin = 4;
        const int32_t power_x = w - power_w - margin;
        const int32_t power_y = (h - power_root_h) / 2;
        power->create(root_, power_x, power_y);
    }
}

void BlockHeader::set_visible(const bool visible) {
    if (root_ == nullptr) {
        return;
    }
    if (visible) {
        lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
    }
}

} // namespace ui