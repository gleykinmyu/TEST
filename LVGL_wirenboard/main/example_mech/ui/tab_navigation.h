#pragma once

#include "mech_layout.h"

#include "lvgl.h"

#include <array>
#include <cstdint>
#include <functional>

namespace ui {

class TabNavigation {
public:
    using TabHandler = std::function<void(int tab_index)>;

    void create(lv_obj_t* parent, int32_t w, TabHandler on_tab);
    void set_active(int tab_index);

private:
    TabHandler on_tab_;
    int active_ = 0;
    lv_obj_t* bar_ = nullptr;
    std::array<lv_obj_t*, 3> tabs_{};

    static void on_tab_event(lv_event_t* e);
};

} // namespace ui