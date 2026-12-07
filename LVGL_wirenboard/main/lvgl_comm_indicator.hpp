#pragma once

#include "lvgl.h"

namespace ui {

class CommIndicator {
public:
    void create(lv_obj_t* parent);
    /// @return true if comm bar visuals changed (caller may force full refresh).
    bool sync_state();

private:
    lv_obj_t* bar_ = nullptr;
    lv_obj_t* label_ = nullptr;
    int last_state_ = -1;
};

} // namespace ui