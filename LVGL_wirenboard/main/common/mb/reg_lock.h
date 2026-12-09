#pragma once

namespace panel {

void reg_lock();
void reg_unlock();

struct RegMutex {
    void lock() { reg_lock(); }
    void unlock() { reg_unlock(); }
};

inline RegMutex reg_mutex;

#ifdef PANEL_REG_LOCK_TEST
int reg_lock_depth_for_test();
bool reg_lock_held_for_test();
#endif

} // namespace panel