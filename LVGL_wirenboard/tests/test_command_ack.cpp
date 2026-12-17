#include "command_ack_tracker.h"

#include "mb/reg_lock.h"
#include "mech_model.h"
#include "ui/props.h"
#include "ui/ui_config.h"

#include <cassert>
#include <cstdint>

namespace {

int test_ack_on_counter_and_holding() {
    panel::MechModel model;
    model.init(1);

    ui::CommandAckTracker ack;
    const int64_t t0 = 1'000'000;

    {
        panel::RegGuard guard;
        model.buttons.set<panel::ClickCounter>(0, 1);
    }

    ack.poll(model, t0);
    ack.on_holding_acked(0);
    assert(ack.active_error() == nullptr);
    return 0;
}

int test_ack_timeout() {
    panel::MechModel model;
    model.init(1);
    ui::CommandAckTracker ack;

    const int64_t t0 = 0;
    {
        panel::RegGuard guard;
        model.buttons.set<panel::ClickCounter>(1, 1);
    }
    ack.poll(model, t0);

    const int64_t t1 =
        t0 + static_cast<int64_t>(ui_config::kCommandAckTimeoutMs) * 1000 + 1;
    ack.poll(model, t1);
    assert(ack.active_error() != nullptr);
    return 0;
}

} // namespace

int run_command_ack_tests() {
    if (test_ack_on_counter_and_holding() != 0) {
        return 1;
    }
    if (test_ack_timeout() != 0) {
        return 1;
    }
    return 0;
}