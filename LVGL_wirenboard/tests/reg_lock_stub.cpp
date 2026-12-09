#include "mb/reg_lock.h"

#include <atomic>

namespace panel {
namespace {

std::atomic<int> g_depth{0};

} // namespace

void reg_lock() {
    g_depth.fetch_add(1, std::memory_order_relaxed);
}

void reg_unlock() {
    g_depth.fetch_sub(1, std::memory_order_relaxed);
}

#ifdef PANEL_REG_LOCK_TEST
int reg_lock_depth_for_test() {
    return g_depth.load(std::memory_order_relaxed);
}

bool reg_lock_held_for_test() {
    return g_depth.load(std::memory_order_relaxed) > 0;
}
#endif

} // namespace panel