#pragma once

#include "lvgl.h"

namespace ui {

class CommIndicator {
public:
    void create(lv_obj_t* parent, int32_t width, int32_t height, int32_t y = 0);
    /// @return true if comm bar visuals changed (caller may force full refresh).
    bool sync_state(int64_t timeout_us);

private:
    lv_obj_t* bar_ = nullptr;
    lv_obj_t* label_ = nullptr;
    int last_state_ = -1;
};

} // namespace ui