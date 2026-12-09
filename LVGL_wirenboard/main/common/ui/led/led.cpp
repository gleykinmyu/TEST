#include "ui/led/led.h"

namespace ui {

void led_create_widget(lv_obj_t* parent, const int32_t x, const int32_t y, const int32_t size,
                       lv_obj_t** led_out) {
    lv_obj_t* led = lv_led_create(parent);
    lv_obj_set_size(led, size, size);
    lv_obj_set_pos(led, x, y);
    *led_out = led;
}

void led_apply_visual(lv_obj_t* led, const uint16_t color, const uint16_t state) {
    const panel::PaletteColor p = panel::palette_color(color);
    lv_led_set_color(led, lv_color_hex((p.r << 16) | (p.g << 8) | p.b));
    if (state != 0) {
        lv_led_on(led);
    } else {
        lv_led_off(led);
    }
    lv_obj_invalidate(led);
}

} // namespace ui