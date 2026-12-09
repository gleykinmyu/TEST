#include "mech_card.h"

namespace ui {

MechCard::MechCard(panel::MechModel& model, const uint8_t title_idx, const uint8_t up_idx,
                   const uint8_t down_idx, const uint8_t led_up_idx, const uint8_t led_down_idx)
    : title_{model.labels, title_idx},
      up_{model.buttons, up_idx},
      down_{model.buttons, down_idx},
      led_up_{model.leds, led_up_idx},
      led_down_{model.leds, led_down_idx} {}

void MechCard::create(lv_obj_t* parent, const int32_t x, const int32_t y, const int32_t card_w,
                      const int32_t card_h) {
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_size(card, card_w, card_h);
    lv_obj_set_pos(card, x, y);
    lv_obj_set_style_pad_all(card, 12, 0);

    const int32_t title_h = 36;
    const int32_t btn_h = 80;
    const int32_t btn_w = card_w - 24 - 48;
    const int32_t led_s = 32;
    const int32_t gap = 16;

    title_.create(card, 0, 0, card_w - 24, title_h);

    const int32_t btn_x = 0;
    up_.create(card, btn_x, title_h + gap, btn_w, btn_h);
    led_up_.create(card, btn_x + btn_w + 12, title_h + gap + (btn_h - led_s) / 2, led_s);

    const int32_t down_y = title_h + gap + btn_h + gap;
    down_.create(card, btn_x, down_y, btn_w, btn_h);
    led_down_.create(card, btn_x + btn_w + 12, down_y + (btn_h - led_s) / 2, led_s);
}

} // namespace ui