#include "motor_card.h"

#include "block_power_control.h"
#include "mech_layout.h"

LV_FONT_DECLARE(lv_font_panel_ui_20);

namespace {

constexpr int32_t kDirArrowScale = 384; // 256 = 100%

void stop_scroll(lv_obj_t* obj) {
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(obj, LV_SCROLLBAR_MODE_OFF);
}

void enlarge_dir_arrow(lv_obj_t* btn) {
    if (btn == nullptr) {
        return;
    }
    stop_scroll(btn);
    lv_obj_t* lbl = lv_obj_get_child(btn, 0);
    if (lbl == nullptr) {
        return;
    }
    lv_obj_set_style_transform_pivot_x(lbl, lv_pct(50), 0);
    lv_obj_set_style_transform_pivot_y(lbl, lv_pct(50), 0);
    lv_obj_set_style_transform_scale(lbl, kDirArrowScale, 0);
}

} // namespace

namespace ui {

MotorCard::MotorCard(panel::MechModel& model, const size_t motor_index, const char* name)
    : model_(model),
      motor_(motor_index),
      name_(name),
      up_(model.buttons, panel::motor_up_btn(motor_index)),
      down_(model.buttons, panel::motor_down_btn(motor_index)) {}

void MotorCard::create(lv_obj_t* parent, const int32_t x, const int32_t y,
                       const int32_t card_w, BlockPowerControl* power_above) {
    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, card_w, kMotorCardH);
    lv_obj_set_pos(root_, x, y);
    lv_obj_set_style_radius(root_, 6, 0);
    // pad 6 + border 2 => content box width is card_w - 16
    lv_obj_set_style_pad_all(root_, 6, 0);
    lv_obj_set_style_border_width(root_, kCardBorderW, 0);
    lv_obj_set_style_border_color(root_, lv_color_hex(kCardBorder), 0);
    lv_obj_set_style_border_opa(root_, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(root_, lv_color_hex(kCardBg), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    stop_scroll(root_);
    lv_obj_add_flag(root_, LV_OBJ_FLAG_OVERFLOW_VISIBLE);

    const int32_t inner_w = card_w - 16;

    int32_t top_y = 4;
    if (power_above != nullptr) {
        constexpr int32_t power_w = kPowerLedSize + 8 + kPowerBtnW + 4 + kPowerBtnW;
        int32_t power_x = (inner_w - power_w) / 2;
        if (power_x < 0) {
            power_x = 0;
        }
        power_above->create(root_, power_x, top_y);
        top_y += kPowerBtnH + kShanketPowerToDirGap;
    }

    name_label_ = lv_label_create(root_);
    lv_obj_set_style_text_font(name_label_, &lv_font_panel_ui_20, 0);
    lv_obj_set_style_text_color(name_label_, lv_color_hex(0xF5F5F5), 0);
    lv_obj_set_style_text_align(name_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(name_label_, inner_w);
    lv_obj_set_pos(name_label_, 0, top_y);
    lv_label_set_text(name_label_, name_);

    int32_t dir_w = kDirBtnW;
    if (card_w >= kShanketCardW) {
        dir_w = card_w - 48;
    }
    const int32_t dir_cap = card_w - 24;
    if (dir_w > dir_cap) {
        dir_w = dir_cap;
    }
    if (dir_w > inner_w) {
        dir_w = inner_w;
    }
    const int32_t btn_x = (inner_w - dir_w) / 2;
    const int32_t up_y = top_y + (power_above != nullptr ? 36 : 28);
    up_.create(root_, btn_x, up_y, dir_w, kDirBtnH);
    enlarge_dir_arrow(up_.widget());

    const int32_t down_y = up_y + kDirBtnH + 12;
    down_.create(root_, btn_x, down_y, dir_w, kDirBtnH);
    enlarge_dir_arrow(down_.widget());

    const int32_t limit_y = kMotorCardH - kLimitRowH - 20;
    limits_.create(root_, 0, limit_y, inner_w);
}

void MotorCard::update() {
    up_.update();
    down_.update();

    uint16_t up_st = 0;
    uint16_t down_st = 0;
    uint16_t up_col = 0;
    uint16_t down_col = 0;
    {
        panel::RegGuard guard;
        const size_t up_led = panel::motor_limit_up_led(motor_);
        const size_t down_led = panel::motor_limit_down_led(motor_);
        up_st = model_.leds.template get<panel::State>(up_led);
        down_st = model_.leds.template get<panel::State>(down_led);
        up_col = model_.leds.template get<panel::Color>(up_led);
        down_col = model_.leds.template get<panel::Color>(down_led);
    }
    limits_.update(up_st, down_st, up_col, down_col);
    apply_stale_opa();
}

void MotorCard::set_stale(const bool stale) {
    stale_ = stale;
    apply_stale_opa();
    limits_.set_stale(stale);
}

void MotorCard::apply_stale_opa() const {
    const lv_opa_t opa = stale_ ? LV_OPA_50 : LV_OPA_COVER;
    if (lv_obj_t* w = up_.widget()) {
        lv_obj_set_style_opa(w, opa, 0);
    }
    if (lv_obj_t* w = down_.widget()) {
        lv_obj_set_style_opa(w, opa, 0);
    }
}

} // namespace ui