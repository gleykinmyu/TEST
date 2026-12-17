#include "command_ack_tracker.h"

#include "mb/reg_lock.h"
#include "ui/ui_config.h"
#include "ui/props.h"

namespace ui {

void CommandAckTracker::poll(panel::MechModel& model, const int64_t now_us) {
    const int64_t timeout_us = static_cast<int64_t>(ui_config::kCommandAckTimeoutMs) * 1000;
    wants_refresh_ = false;

    for (size_t i = 0; i < panel::kButtonCount; ++i) {
        uint16_t counter = 0;
        uint16_t enabled = 0;
        {
            panel::RegGuard guard;
            counter = model.buttons.template get<panel::ClickCounter>(i);
            enabled = model.buttons.template get<panel::Enabled>(i);
        }

        if (counter != last_counter_[i]) {
            if (counter > last_counter_[i] && enabled != 0) {
                pending_[i].active = true;
                pending_[i].started_us = now_us;
            }
            last_counter_[i] = counter;
        }

        if (pending_[i].active && (now_us - pending_[i].started_us) >= timeout_us) {
            set_error("Нет подтверждения");
        }
    }
}

void CommandAckTracker::on_holding_acked(const size_t button_index) {
    if (button_index >= panel::kButtonCount) {
        return;
    }
    pending_[button_index].active = false;
    if (active_error_ != nullptr) {
        bool any_pending = false;
        for (const Pending& p : pending_) {
            if (p.active) {
                any_pending = true;
                break;
            }
        }
        if (!any_pending) {
            clear_error();
        }
    }
}

const char* CommandAckTracker::active_error() const {
    return active_error_;
}

const char* CommandAckTracker::take_error() {
    wants_refresh_ = false;
    return active_error_;
}

bool CommandAckTracker::wants_refresh() const {
    return wants_refresh_;
}

void CommandAckTracker::set_error(const char* text) {
    if (active_error_ == text) {
        return;
    }
    active_error_ = text;
    wants_refresh_ = true;
}

void CommandAckTracker::clear_error() {
    if (active_error_ == nullptr) {
        return;
    }
    active_error_ = nullptr;
    wants_refresh_ = true;
}

} // namespace ui