#pragma once

#include "button_model.h"

#include "lvgl.h"

namespace ui {

class LvglButtonView {
public:
    explicit LvglButtonView(panel::ButtonModel& model);
    void create(lv_obj_t* parent);
    /// @return true if any widget visuals were updated.
    bool sync_from_model();

private:
    static void on_button_clicked(lv_event_t* e);
    static void on_button_press_state(lv_event_t* e);

    struct BtnWidgets {
        lv_obj_t* btn = nullptr;
        lv_obj_t* label = nullptr;
        bool enabled = true;
        uint8_t color = 0;
        char text[panel::kLabelByteLen + 1]{};
        uint16_t count = 0;
    };

    panel::ButtonModel& model_;
    BtnWidgets widgets_[panel::kButtonCount]{};
};

} // namespace ui