#include "mech_screen.h"

#include "board_driver.hpp"
#include "mb/wb_master_activity.h"
#include "mech_layout.h"
#include "ui/ui_config.h"

#include "esp_timer.h"

#include <cstdint>

namespace ui {

namespace {

constexpr const char* kMotorNames[panel::kMotorCount] = {
    "Л1", "Л2", "Л3", "Л4", "Л5", "Л6", "Л7", "Л8", "Ш1", "Ш2", "Ш3",
};

} // namespace

MechScreen::MechScreen(panel::MechModel& model)
    : model_(model),
      status_(model.status),
      motors_{MotorCard{model, 0, kMotorNames[0]},
              MotorCard{model, 1, kMotorNames[1]},
              MotorCard{model, 2, kMotorNames[2]},
              MotorCard{model, 3, kMotorNames[3]},
              MotorCard{model, 4, kMotorNames[4]},
              MotorCard{model, 5, kMotorNames[5]},
              MotorCard{model, 6, kMotorNames[6]},
              MotorCard{model, 7, kMotorNames[7]},
              MotorCard{model, 8, kMotorNames[8]},
              MotorCard{model, 9, kMotorNames[9]},
              MotorCard{model, 10, kMotorNames[10]}},
      powers_{BlockPowerControl{model, 0},
              BlockPowerControl{model, 1},
              BlockPowerControl{model, 2},
              BlockPowerControl{model, 3},
              BlockPowerControl{model, 4}} {}

void MechScreen::build(lv_obj_t* parent) {
    lv_obj_t* scr = parent;
    lv_obj_set_style_bg_color(scr, lv_color_hex(kScreenBg), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(scr, LV_SCROLLBAR_MODE_OFF);

    const int32_t content_y = kTabH;
    const int32_t content_h = board::kDisplayHeight - kTabH - kStatusH;
    const int32_t status_y = board::kDisplayHeight - kStatusH;

    status_.create(parent, board::kDisplayWidth, status_y);

    tab0_.create(parent, 0, content_y, board::kDisplayWidth, content_h, nullptr,
                 &powers_[0], motors_.data(), kTab0Motors,
                 sizeof(kTab0Motors) / sizeof(size_t), nullptr);
    tab1_.create(parent, 0, content_y, board::kDisplayWidth, content_h, nullptr,
                 &powers_[1], motors_.data(), kTab1Motors,
                 sizeof(kTab1Motors) / sizeof(size_t), nullptr);

    tab2_powers_ = {&powers_[2], &powers_[3], &powers_[4]};
    tab2_.create(parent, 0, content_y, board::kDisplayWidth, content_h, nullptr, nullptr,
                 motors_.data(), kTab2Motors, sizeof(kTab2Motors) / sizeof(size_t),
                 tab2_powers_.data());

    tabs_.create(parent, board::kDisplayWidth, [this](const int idx) { show_tab(idx); });
    show_tab(0);

    tab0_.update();
    tab1_.update();
    tab2_.update();
}

void MechScreen::show_tab(const int tab_index) {
    tabs_.set_active(tab_index);
    tab0_.set_visible(tab_index == 0);
    tab1_.set_visible(tab_index == 1);
    tab2_.set_visible(tab_index == 2);
}

void MechScreen::update() {
    model_.buttons.dirty().take([this](const size_t i) {
        ack_.on_holding_acked(i);
        const size_t motor = i / 2;
        if (i < panel::kDirButtonCount && motor < panel::kMotorCount) {
            motors_[motor].update();
        } else if (i >= panel::kDirButtonCount) {
            const size_t block = (i - panel::kDirButtonCount) / 2;
            if (block < panel::kBlockCount) {
                powers_[block].update();
            }
        }
    });

    model_.leds.dirty().take([this](const size_t i) {
        if (i < panel::kLimitLedCount) {
            const size_t motor = i / 2;
            motors_[motor].update();
        } else {
            const size_t block = i - panel::kLimitLedCount;
            powers_[block].update();
        }
    });

    model_.status.dirty().take([this](const size_t) { status_.update_status(); });

    if (ack_.wants_refresh() || status_.dirty()) {
        if (const char* err = ack_.take_error()) {
            status_.set_error(err);
        } else {
            status_.clear_error();
        }
    }
    status_.mark_clean();
}

bool MechScreen::dirty() const {
    return model_.buttons.dirty().any() || model_.leds.dirty().any() ||
           model_.status.dirty().any() || ack_.wants_refresh() || status_.dirty();
}

bool MechScreen::tick(const int64_t timeout_us) {
    const int64_t now_us = esp_timer_get_time();
    ack_.poll(model_, now_us);

    bool activity = status_.sync_comm(timeout_us);
    activity = ack_.wants_refresh() || activity;

    const panel::WbCommState st = panel::wb_master_activity_state(now_us, timeout_us);
    if (st == panel::WbCommState::Timeout) {
        if (!comm_stale_) {
            apply_comm_stale(true);
        }
    } else if (st == panel::WbCommState::Active) {
        if (comm_stale_) {
            apply_comm_stale(false);
        }
    }

  if (const char* err = ack_.active_error()) {
        status_.set_error(err);
    }

    return activity;
}

void MechScreen::apply_comm_stale(const bool stale) {
    comm_stale_ = stale;
    tab0_.set_stale(stale);
    tab1_.set_stale(stale);
    tab2_.set_stale(stale);
}

} // namespace ui