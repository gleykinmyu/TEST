#pragma once

namespace panel {

void reg_lock();
void reg_unlock();

class RegGuard {
public:
    RegGuard() { reg_lock(); }
    ~RegGuard() { reg_unlock(); }

    RegGuard(const RegGuard&) = delete;
    RegGuard& operator=(const RegGuard&) = delete;
};

#ifdef PANEL_REG_LOCK_TEST
int reg_lock_depth_for_test();
bool reg_lock_held_for_test();
#endif

} // namespace panel