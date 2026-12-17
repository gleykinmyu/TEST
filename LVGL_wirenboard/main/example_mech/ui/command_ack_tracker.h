#pragma once

#include "mech_model.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace ui {

class CommandAckTracker {
public:
    void poll(panel::MechModel& model, int64_t now_us);
    void on_holding_acked(size_t button_index);
    const char* active_error() const;
    const char* take_error();
    bool wants_refresh() const;

private:
    struct Pending {
        bool active = false;
        int64_t started_us = 0;
    };

    std::array<uint16_t, panel::kButtonCount> last_counter_{};
    std::array<Pending, panel::kButtonCount> pending_{};
    const char* active_error_ = nullptr;
    bool wants_refresh_ = false;

    void set_error(const char* text);
    void clear_error();
};

} // namespace ui