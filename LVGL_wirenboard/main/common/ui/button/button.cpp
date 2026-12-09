#include "ui/button/button.h"

LV_FONT_DECLARE(lv_font_panel_ui_20);

namespace ui {

void button_create_widgets(lv_obj_t* parent, const int32_t x, const int32_t y, const int32_t w,
                           const int32_t h, lv_obj_t** btn_out, lv_obj_t** label_out) {
    lv_obj_t* btn = lv_button_create(parent);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_pos(btn, x, y);

    lv_obj_t* label = lv_label_create(btn);
    lv_obj_center(label);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_font(label, &lv_font_panel_ui_20, 0);

    *btn_out = btn;
    *label_out = label;
}

void button_apply_visual(lv_obj_t* btn, lv_obj_t* label, const bool enabled, const uint16_t color,
                         const char* text) {
    lv_label_set_text(label, text);
    lv_obj_center(label);

    const panel::PaletteColor p = panel::palette_color(color);
    lv_obj_set_style_bg_color(btn, lv_color_hex((p.r << 16) | (p.g << 8) | p.b), 0);

    if (enabled) {
        lv_obj_clear_state(btn, LV_STATE_DISABLED);
        lv_obj_set_style_opa(btn, LV_OPA_COVER, 0);
    } else {
        lv_obj_add_state(btn, LV_STATE_DISABLED);
        lv_obj_set_style_opa(btn, LV_OPA_40, 0);
    }

    lv_obj_invalidate(btn);
}

} // namespace ui