#pragma once

#include "lvgl.h"

#include <cstdint>

namespace panel {
class Modbus;
}

namespace ui {

struct UiApp {
    void* ctx;
    void (*build)(void* ctx, lv_obj_t* screen);
    void (*update)(void* ctx);
    bool (*dirty)(void* ctx);
    bool (*tick)(void* ctx, int64_t timeout_us);
};

void ui_task_start(const UiApp& app, panel::Modbus& modbus);

template<class Screen>
void ui_task_start(Screen& screen, panel::Modbus& modbus) {
    ui_task_start(UiApp{
                      &screen,
                      [](void* ctx, lv_obj_t* scr) { static_cast<Screen*>(ctx)->build(scr); },
                      [](void* ctx) { static_cast<Screen*>(ctx)->update(); },
                      [](void* ctx) { return static_cast<Screen*>(ctx)->dirty(); },
                      [](void* ctx, int64_t timeout_us) {
                          return static_cast<Screen*>(ctx)->tick(timeout_us);
                      },
                  },
                  modbus);
}

} // namespace ui
