#include "wb_master_activity.h"

#include <atomic>

namespace panel {
namespace {

std::atomic<int64_t> g_last_us{-1};
std::atomic<int64_t> g_boot_us{0};

} // namespace

void wb_master_activity_note(const int64_t mono_us) {
    g_last_us.store(mono_us, std::memory_order_release);
}

int64_t wb_master_activity_last_us() {
    return g_last_us.load(std::memory_order_acquire);
}

WbCommState wb_master_activity_state(const int64_t now_us, const int64_t timeout_us) {
    const int64_t last = g_last_us.load(std::memory_order_acquire);
    if (last < 0) {
        if (now_us - g_boot_us.load(std::memory_order_relaxed) < timeout_us) {
            return WbCommState::Waiting;
        }
        return WbCommState::Timeout;
    }
    if (now_us - last <= timeout_us) {
        return WbCommState::Active;
    }
    return WbCommState::Timeout;
}

#ifdef WB_MASTER_ACTIVITY_TEST
void wb_master_activity_reset_for_test() {
    g_last_us.store(-1, std::memory_order_relaxed);
    g_boot_us.store(0, std::memory_order_relaxed);
}

void wb_master_activity_set_last_for_test(const int64_t mono_us) {
    g_last_us.store(mono_us, std::memory_order_relaxed);
}
#endif

} // namespace panel