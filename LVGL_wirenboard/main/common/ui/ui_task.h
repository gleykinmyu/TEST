#pragma once

#include "lvgl.h"

namespace panel {
class Modbus;
}

namespace ui {

struct UiApp {
    void* ctx;
    void (*build)(void* ctx, lv_obj_t* screen);
    void (*update)(void* ctx);
    bool (*dirty)(void* ctx);
};

void ui_task_start(const UiApp& app, panel::Modbus& modbus);

template<class Screen>
void ui_task_start(Screen& screen, panel::Modbus& modbus) {
    ui_task_start(UiApp{
                      &screen,
                      [](void* ctx, lv_obj_t* scr) { static_cast<Screen*>(ctx)->build(scr); },
                      [](void* ctx) { static_cast<Screen*>(ctx)->update(); },
                      [](void* ctx) { return static_cast<Screen*>(ctx)->dirty(); },
                  },
                  modbus);
}

} // namespace ui
