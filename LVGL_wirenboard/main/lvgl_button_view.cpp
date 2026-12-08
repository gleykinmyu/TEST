#include "lvgl_button_view.hpp"

#include "app_config.h"
#include "latency_diag.hpp"
#include "modbus_notify.hpp"
#include "palette.h"
#include "ui_trace.hpp"

LV_FONT_DECLARE(lv_font_panel_ui_20);

#include <cstring>

namespace ui {

LvglButtonView::LvglButtonView(panel::ButtonModel& model) : model_(model) {}

void LvglButtonView::create(lv_obj_t* parent) {
    static constexpr int cols = 3;
    static constexpr int rows = 2;
    static constexpr int pad = 12;
    const int content_h =
        app_config::kDisplayHeight - app_config::kStatusBarHeight - app_config::kCommBarHeight;
    const int bw = (app_config::kDisplayWidth - pad * (cols + 1)) / cols;
    const int bh = (content_h - pad * (rows + 1)) / rows;

    for (int i = 0; i < static_cast<int>(panel::kButtonCount); ++i) {
        const int col = i % cols;
        const int row = i / cols;
        lv_obj_t* btn = lv_button_create(parent);
        lv_obj_set_size(btn, bw, bh);
        lv_obj_set_pos(btn, pad + col * (bw + pad),
                       app_config::kCommBarHeight + pad + row * (bh + pad));
        lv_obj_add_event_cb(btn, on_button_clicked, LV_EVENT_CLICKED, this);
        lv_obj_add_event_cb(btn, on_button_press_state, LV_EVENT_PRESSED, this);
        lv_obj_add_event_cb(btn, on_button_press_state, LV_EVENT_RELEASED, this);
        lv_obj_add_event_cb(btn, on_button_press_state, LV_EVENT_PRESS_LOST, this);

        lv_obj_t* lbl = lv_label_create(btn);
        lv_obj_center(lbl);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_CLIP);
        lv_obj_set_style_text_font(lbl, &lv_font_panel_ui_20, 0);

        widgets_[i].btn = btn;
        widgets_[i].label = lbl;
        lv_obj_set_user_data(btn, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
    }
    sync_from_model();
}

void LvglButtonView::on_button_press_state(lv_event_t* e) {
    auto* self = static_cast<LvglButtonView*>(lv_event_get_user_data(e));
    lv_obj_t* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    const size_t idx = static_cast<size_t>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(btn)));
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        self->model_.on_pressed(idx);
        latency_diag::touch_notify_begin();
        modbus_notify::notify_discrete_input(idx);
        latency_diag::touch_notify_end();
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        self->model_.on_released(idx);
        latency_diag::touch_notify_begin();
        modbus_notify::notify_discrete_input(idx);
        latency_diag::touch_notify_end();
    }
}

void LvglButtonView::on_button_clicked(lv_event_t* e) {
    auto* self = static_cast<LvglButtonView*>(lv_event_get_user_data(e));
    lv_obj_t* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    const size_t idx = static_cast<size_t>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(btn)));
    if (self->model_.on_click(idx)) {
        const uint16_t counter = self->model_.snapshot(idx).click_count;
        latency_diag::touch_notify_begin();
        modbus_notify::notify_button_press(idx, counter);
        latency_diag::touch_notify_end();
    }
}

bool LvglButtonView::sync_from_model() {
    bool changed = false;
    const auto snaps = model_.snapshot_all();
    for (size_t i = 0; i < panel::kButtonCount; ++i) {
        const auto& s = snaps[i];
        BtnWidgets& w = widgets_[i];
        if (std::strncmp(w.text, s.label, sizeof(w.text)) != 0) {
            lv_label_set_text(w.label, s.label);
            lv_obj_center(w.label);
            lv_obj_invalidate(w.btn);
            std::strncpy(w.text, s.label, sizeof(w.text));
            ui_trace::note_sync_label_applied(static_cast<uint8_t>(i));
            changed = true;
        }
        if (w.color != s.color_index) {
            const uint16_t c565 = panel::palette_rgb565(s.color_index);
            lv_obj_set_style_bg_color(w.btn, lv_color_hex(panel::kPalette[s.color_index % panel::kPaletteCount].r << 16 |
                                                          panel::kPalette[s.color_index % panel::kPaletteCount].g << 8 |
                                                          panel::kPalette[s.color_index % panel::kPaletteCount].b),
                                      0);
            LV_UNUSED(c565);
            w.color = s.color_index;
            lv_obj_invalidate(w.btn);
            ui_trace::note_sync_color_applied(static_cast<uint8_t>(i), s.color_index);
            changed = true;
        }
        if (w.enabled != s.enabled) {
            if (s.enabled) {
                lv_obj_clear_state(w.btn, LV_STATE_DISABLED);
                lv_obj_set_style_opa(w.btn, LV_OPA_COVER, 0);
            } else {
                lv_obj_add_state(w.btn, LV_STATE_DISABLED);
                lv_obj_set_style_opa(w.btn, LV_OPA_40, 0);
            }
            w.enabled = s.enabled;
            lv_obj_invalidate(w.btn);
            ui_trace::note_sync_enabled_applied(static_cast<uint8_t>(i), s.enabled);
            changed = true;
        }
        w.count = s.click_count;
    }
    return changed;
}

} // namespace ui