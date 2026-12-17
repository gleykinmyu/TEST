#pragma once

#include "ui/label/label.h"
#include "ui/label/label_bank.h"
#include "ui/lvgl_comm_indicator.hpp"

#include "lvgl.h"

#include <cstdint>

namespace ui {

class GlobalStatusBar {
public:
    explicit GlobalStatusBar(panel::LabelBank<1>& status_bank);

    void create(lv_obj_t* parent, int32_t width, int32_t y);
    bool sync_comm(int64_t timeout_us);
    void update_status();
    void set_error(const char* text);
    void clear_error();
    bool dirty() const;
    void mark_clean();

private:
    Label<panel::LabelBank<1>> status_label_;
    CommIndicator comm_;
    lv_obj_t* root_ = nullptr;
    lv_obj_t* error_label_ = nullptr;
    bool error_dirty_ = false;
    bool has_error_ = false;
};

} // namespace ui