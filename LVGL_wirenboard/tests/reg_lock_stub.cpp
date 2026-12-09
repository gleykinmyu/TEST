#include "mb/reg_lock.h"

#include <cassert>
#include <mutex>

namespace panel {
namespace {

std::mutex g_mutex;
thread_local int g_depth{0};

} // namespace

void reg_lock() {
    if (g_depth != 0) {
        assert(false && "recursive reg_lock");
    }
    g_mutex.lock();
    g_depth = 1;
}

void reg_unlock() {
    assert(g_depth == 1);
    g_depth = 0;
    g_mutex.unlock();
}

#ifdef PANEL_REG_LOCK_TEST
int reg_lock_depth_for_test() {
    return g_depth;
}
#endif

} // namespace panel