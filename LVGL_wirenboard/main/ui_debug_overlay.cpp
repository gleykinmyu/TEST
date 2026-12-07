#include "ui_debug_overlay.hpp"

#include "app_config.h"

#if defined(APP_DISPLAY_DIAG) && APP_DISPLAY_DIAG

namespace ui {

void DebugOverlay::create(lv_obj_t* parent) {
    static constexpr int kThickness = 2;
    static constexpr uint32_t kColors[] = {0xFF0000, 0x00FF00, 0x0000FF, 0xFFFF00};

    const int w = app_config::kDisplayWidth;
    const int h = app_config::kDisplayHeight;

    struct Edge {
        int x;
        int y;
        int ew;
        int eh;
    };
    const Edge edges[] = {
        {0, 0, w, kThickness},
        {0, h - kThickness, w, kThickness},
        {0, 0, kThickness, h},
        {w - kThickness, 0, kThickness, h},
    };

    for (size_t i = 0; i < sizeof(edges) / sizeof(edges[0]); ++i) {
        lv_obj_t* bar = lv_obj_create(parent);
        lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(bar, LV_OBJ_FLAG_IGNORE_LAYOUT);
        lv_obj_set_pos(bar, edges[i].x, edges[i].y);
        lv_obj_set_size(bar, edges[i].ew, edges[i].eh);
        lv_obj_set_style_radius(bar, 0, 0);
        lv_obj_set_style_border_width(bar, 0, 0);
        lv_obj_set_style_pad_all(bar, 0, 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(bar, lv_color_hex(kColors[i % 4]), 0);
    }

    lv_obj_t* mark = lv_label_create(parent);
    lv_obj_add_flag(mark, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(mark, kThickness + 2, h - 20);
    lv_label_set_text(mark, "DIAG");
}

} // namespace ui

#else

namespace ui {

void DebugOverlay::create(lv_obj_t*) {}

} // namespace ui

#endif