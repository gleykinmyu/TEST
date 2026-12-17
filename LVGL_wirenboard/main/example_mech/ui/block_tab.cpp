#include "block_tab.h"

#include "mech_layout.h"

namespace ui {

void BlockTab::create(lv_obj_t* parent, const int32_t x, const int32_t y, const int32_t w,
                      const int32_t h, const char* header_title, BlockPowerControl* header_power,
                      MotorCard* motors, const size_t* motor_indices, const size_t motor_count,
                      BlockPowerControl* const* per_card_power) {
    container_ = lv_obj_create(parent);
    lv_obj_set_size(container_, w, h);
    lv_obj_set_pos(container_, x, y);
    lv_obj_set_style_radius(container_, 0, 0);
    lv_obj_set_style_bg_color(container_, lv_color_hex(kScreenBg), 0);
    lv_obj_set_style_bg_opa(container_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(container_, 0, 0);
    lv_obj_set_style_pad_all(container_, 0, 0);
    lv_obj_clear_flag(container_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(container_, LV_SCROLLBAR_MODE_OFF);

    motors_ = motors;
    motor_indices_ = motor_indices;
    motor_count_ = motor_count;
    header_power_ = header_power;
    per_card_power_ = per_card_power;

    // Power-only header is 44px. y + gap keep row_y at 52 (~48 + pad) so the
    // 340px cards stay inside the tab (content height 396).
    constexpr int32_t kHeaderY = 4;
    constexpr int32_t kBelowHeader = 4;
    header_.create(container_, kContentPad, kHeaderY, w - kContentPad * 2, header_title,
                   header_power);

    const int32_t card_w = (per_card_power != nullptr) ? kShanketCardW : kMotorCardW;
    const int32_t row_w = static_cast<int32_t>(motor_count) * card_w +
                          static_cast<int32_t>(motor_count > 0 ? motor_count - 1 : 0) * kCardGap;
    const int32_t row_x = (w - row_w) / 2;
    const int32_t header_h = header_.height();
    const int32_t row_y = (header_h > 0) ? (kHeaderY + header_h + kBelowHeader) : kContentPad;

    for (size_t i = 0; i < motor_count; ++i) {
        const int32_t card_x = row_x + static_cast<int32_t>(i) * (card_w + kCardGap);
        BlockPowerControl* power = nullptr;
        if (per_card_power != nullptr) {
            power = per_card_power[i];
        }
        motors[motor_indices[i]].create(container_, card_x, row_y, card_w, power);
    }
}

void BlockTab::set_visible(const bool visible) {
    if (container_ == nullptr) {
        return;
    }
    if (visible) {
        lv_obj_clear_flag(container_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(container_, LV_OBJ_FLAG_HIDDEN);
    }
}

void BlockTab::update() {
    if (header_power_ != nullptr) {
        header_power_->update();
    }
    if (per_card_power_ != nullptr) {
        for (size_t i = 0; i < motor_count_; ++i) {
            if (per_card_power_[i] != nullptr) {
                per_card_power_[i]->update();
            }
        }
    }
    for (size_t i = 0; i < motor_count_; ++i) {
        motors_[motor_indices_[i]].update();
    }
}

void BlockTab::set_stale(const bool stale) {
    if (header_power_ != nullptr) {
        header_power_->set_stale(stale);
    }
    if (per_card_power_ != nullptr) {
        for (size_t i = 0; i < motor_count_; ++i) {
            if (per_card_power_[i] != nullptr) {
                per_card_power_[i]->set_stale(stale);
            }
        }
    }
    for (size_t i = 0; i < motor_count_; ++i) {
        motors_[motor_indices_[i]].set_stale(stale);
    }
}

} // namespace ui