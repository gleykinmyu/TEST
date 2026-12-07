#include "lvgl_comm_indicator.hpp"

#include "app_config.h"
#include "wb_master_activity.h"

#include "esp_timer.h"

LV_FONT_DECLARE(lv_font_panel_ui_20);

namespace ui {

void CommIndicator::create(lv_obj_t* parent) {
    bar_ = lv_obj_create(parent);
    lv_obj_set_size(bar_, app_config::kDisplayWidth, app_config::kCommBarHeight);
    lv_obj_set_pos(bar_, 0, 0);
    lv_obj_set_style_radius(bar_, 0, 0);
    lv_obj_set_style_border_width(bar_, 0, 0);
    lv_obj_set_style_pad_all(bar_, 4, 0);
    lv_obj_set_style_bg_color(bar_, lv_color_hex(0x5A5E66), 0);
    lv_obj_set_style_bg_opa(bar_, LV_OPA_COVER, 0);

    label_ = lv_label_create(bar_);
    lv_obj_set_style_text_font(label_, &lv_font_panel_ui_20, 0);
    lv_obj_set_style_text_color(label_, lv_color_hex(0xF5F5F5), 0);
    lv_label_set_text(label_, "Ожидание WB");
    last_state_ = static_cast<int>(panel::WbCommState::Waiting);
}

bool CommIndicator::sync_state() {
    const int64_t now = esp_timer_get_time();
    const panel::WbCommState st = panel::wb_master_activity_state(
        now, static_cast<int64_t>(app_config::kWbCommTimeoutMs) * 1000);
    const int ist = static_cast<int>(st);
    if (ist == last_state_) {
        return false;
    }
    last_state_ = ist;
    switch (st) {
    case panel::WbCommState::Waiting:
        lv_obj_set_style_bg_color(bar_, lv_color_hex(0x5A5E66), 0);
        lv_label_set_text(label_, "Ожидание WB");
        break;
    case panel::WbCommState::Active:
        lv_obj_set_style_bg_color(bar_, lv_color_hex(0x2E7D32), 0);
        lv_label_set_text(label_, "Обмен с WB");
        break;
    case panel::WbCommState::Timeout:
        lv_obj_set_style_bg_color(bar_, lv_color_hex(0xB71C1C), 0);
        lv_label_set_text(label_, "Нет опроса WB");
        break;
    }
    lv_obj_invalidate(bar_);
    return true;
}

} // namespace ui