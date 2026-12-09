#include "mech_screen.h"

#include "board_driver.hpp"
#include "ui/ui_config.h"

#include <cstdint>

namespace ui {

MechScreen::MechScreen(panel::MechModel& model)
    : model_(model),
      cards_{MechCard{model, 0, 0, 1, 0, 1}, MechCard{model, 1, 2, 3, 2, 3}} {}

void MechScreen::build(lv_obj_t* parent) {
    constexpr int32_t content_y = ui_config::kCommBarHeight;
    constexpr int32_t content_h = board::kDisplayHeight - content_y;
    constexpr int32_t pad = 16;
    constexpr int32_t card_w = (board::kDisplayWidth - pad * 3) / 2;
    constexpr int32_t card_h = content_h - pad * 2;

    cards_[0].create(parent, pad, content_y + pad, card_w, card_h);
    cards_[1].create(parent, pad * 2 + card_w, content_y + pad, card_w, card_h);
}

void MechScreen::update() {
    model_.buttons.dirty().take([&](const size_t i) { cards_[i / 2].button(i % 2).update(); });
    model_.labels.dirty().take([&](const size_t i) { cards_[i].title().update(); });
    model_.leds.dirty().take([&](const size_t i) { cards_[i / 2].led(i % 2).update(); });
}

bool MechScreen::dirty() const {
    return model_.buttons.dirty().any() || model_.labels.dirty().any() ||
           model_.leds.dirty().any();
}

} // namespace ui