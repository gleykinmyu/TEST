#pragma once

#include <cstdint>

namespace panel {

enum class WbCommState : uint8_t {
    Waiting = 0,
    Active,
    Timeout,
};

/// Monotonic microseconds of last addressed RTU request accepted for this slave (not Fast Modbus broadcast).
void wb_master_activity_note(int64_t mono_us);
int64_t wb_master_activity_last_us();

WbCommState wb_master_activity_state(int64_t now_us, int64_t timeout_us);

#ifdef WB_MASTER_ACTIVITY_TEST
void wb_master_activity_reset_for_test();
void wb_master_activity_set_last_for_test(int64_t mono_us);
#endif

} // namespace panel