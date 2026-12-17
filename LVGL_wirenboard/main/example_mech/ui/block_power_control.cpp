#include "block_power_control.h"

#include "mech_layout.h"

namespace {

void stop_scroll(lv_obj_t* obj) {
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(obj, LV_SCROLLBAR_MODE_OFF);
}

void fit_power_label(lv_obj_t* btn) {
    if (btn == nullptr) {
        return;
    }
    // Theme pad_hor is ~20px; «ВЫКЛ» (~56px at font 20) needs the 72px width.
    lv_obj_set_style_pad_hor(btn, 4, 0);
    lv_obj_set_style_pad_ver(btn, 2, 0);
    stop_scroll(btn);
}

} // namespace

namespace ui {

BlockPowerControl::BlockPowerControl(panel::MechModel& model, const size_t block_index)
    : model_(model),
      block_(block_index),
      power_led_(model.leds, panel::block_power_led(block_index)),
      on_(model.buttons, panel::block_on_btn(block_index)),
      off_(model.buttons, panel::block_off_btn(block_index)) {}

void BlockPowerControl::create(lv_obj_t* parent, const int32_t x, const int32_t y) {
    constexpr int32_t w = kPowerLedSize + 8 + kPowerBtnW + 4 + kPowerBtnW;
    constexpr int32_t h = kPowerBtnH + 4;

    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, w, h);
    lv_obj_set_pos(root_, x, y);
    lv_obj_set_style_bg_opa(root_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(root_, 0, 0);
    lv_obj_set_style_pad_all(root_, 0, 0);
    lv_obj_set_style_radius(root_, 0, 0);
    stop_scroll(root_);
    lv_obj_add_flag(root_, LV_OBJ_FLAG_OVERFLOW_VISIBLE);

    power_led_.create(root_, 0, (h - kPowerLedSize) / 2, kPowerLedSize);

    const int32_t btn_y = (h - kPowerBtnH) / 2;
    on_.create(root_, kPowerLedSize + 8, btn_y, kPowerBtnW, kPowerBtnH);
    off_.create(root_, kPowerLedSize + 8 + kPowerBtnW + 4, btn_y, kPowerBtnW, kPowerBtnH);
    fit_power_label(on_.widget());
    fit_power_label(off_.widget());
}

void BlockPowerControl::update() {
    power_led_.update();
    on_.update();
    off_.update();
    apply_stale_opa();
}

void BlockPowerControl::set_stale(const bool stale) {
    stale_ = stale;
    apply_stale_opa();
}

void BlockPowerControl::apply_stale_opa() const {
    if (root_ == nullptr) {
        return;
    }
    lv_obj_set_style_opa(root_, stale_ ? LV_OPA_50 : LV_OPA_COVER, 0);
}

} // namespace ui