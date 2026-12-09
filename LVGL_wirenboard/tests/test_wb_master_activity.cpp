#include "mb/wb_master_activity.h"

#include <cassert>

int run_wb_master_activity_tests() {
    panel::wb_master_activity_reset_for_test();

    constexpr int64_t kTimeout = 3'000'000;
    assert(panel::wb_master_activity_state(1'000'000, kTimeout) ==
           panel::WbCommState::Waiting);
    assert(panel::wb_master_activity_state(3'500'000, kTimeout) ==
           panel::WbCommState::Timeout);

    panel::wb_master_activity_reset_for_test();
    panel::wb_master_activity_note(10'000'000);
    assert(panel::wb_master_activity_state(11'000'000, kTimeout) ==
           panel::WbCommState::Active);
    assert(panel::wb_master_activity_state(14'000'000, kTimeout) ==
           panel::WbCommState::Timeout);

    panel::wb_master_activity_note(20'000'000);
    assert(panel::wb_master_activity_state(20'500'000, kTimeout) ==
           panel::WbCommState::Active);
    return 0;
}