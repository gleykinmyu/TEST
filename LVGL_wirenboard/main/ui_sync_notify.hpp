#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#if defined(APP_LVGL_NOTIFY_SYNC) && APP_LVGL_NOTIFY_SYNC

void ui_sync_notify_register_task(TaskHandle_t task);
extern "C" void ui_sync_notify_generation_changed();

#else

inline void ui_sync_notify_register_task(TaskHandle_t) {}
inline void ui_sync_notify_generation_changed() {}

#endif