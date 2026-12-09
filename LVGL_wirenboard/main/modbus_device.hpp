#pragma once

#include "registers.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace modbus_device {

void start();
panel::Registers& registers();
void set_ui_task(TaskHandle_t task);

// BasicLockable over mbc_slave_lock/unlock: the same non-recursive lock the standard
// register callbacks take, so never hold it while calling a standard FC handler.
struct RegMutex {
    void lock();
    void unlock();
};

inline RegMutex reg_mutex;

} // namespace modbus_device