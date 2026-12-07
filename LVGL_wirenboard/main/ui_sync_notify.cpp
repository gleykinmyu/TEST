#include "ui_sync_notify.hpp"

#if defined(APP_LVGL_NOTIFY_SYNC) && APP_LVGL_NOTIFY_SYNC

namespace {
TaskHandle_t s_lvgl_ui_task = nullptr;
} // namespace

void ui_sync_notify_register_task(const TaskHandle_t task) {
    s_lvgl_ui_task = task;
}

extern "C" void ui_sync_notify_generation_changed() {
    if (s_lvgl_ui_task != nullptr) {
        xTaskNotifyGive(s_lvgl_ui_task);
    }
}

#endif