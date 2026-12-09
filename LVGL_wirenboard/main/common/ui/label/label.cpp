#include "ui/label/label.h"

LV_FONT_DECLARE(lv_font_panel_ui_20);

namespace ui {

void label_create_widgets(lv_obj_t* parent, const int32_t x, const int32_t y, const int32_t w,
                          const int32_t h, lv_obj_t** label_out) {
    lv_obj_t* label = lv_label_create(parent);
    lv_obj_set_size(label, w, h);
    lv_obj_set_pos(label, x, y);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(label, &lv_font_panel_ui_20, 0);
    *label_out = label;
}

void label_apply_visual(lv_obj_t* label, const uint16_t color, const char* text) {
    lv_label_set_text(label, text);
    const panel::PaletteColor p = panel::palette_color(color);
    lv_obj_set_style_text_color(label, lv_color_hex((p.r << 16) | (p.g << 8) | p.b), 0);
    lv_obj_invalidate(label);
}

} // namespace ui