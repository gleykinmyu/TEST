#include "test_screen.h"

#include "board_driver.hpp"
#include "ui/ui_config.h"

#include <cstddef>
#include <cstdint>

namespace ui {
namespace {

void button_grid_rect(const size_t index, int32_t& x, int32_t& y, int32_t& w, int32_t& h) {
    static constexpr int cols = 3;
    static constexpr int rows = 2;
    static constexpr int pad = 12;
    const int content_h = board::kDisplayHeight - ui_config::kCommBarHeight;
    const int bw = (board::kDisplayWidth - pad * (cols + 1)) / cols;
    const int bh = (content_h - pad * (rows + 1)) / rows;
    const int col = static_cast<int>(index) % cols;
    const int row = static_cast<int>(index) / cols;
    w = bw;
    h = bh;
    x = pad + col * (bw + pad);
    y = pad + row * (bh + pad);
}

} // namespace

TestScreen::TestScreen(panel::TestModel& model)
    : model_(model),
      buttons_{Button<panel::ButtonBank<panel::kButtonCount>>{model.buttons, 0},
               Button<panel::ButtonBank<panel::kButtonCount>>{model.buttons, 1},
               Button<panel::ButtonBank<panel::kButtonCount>>{model.buttons, 2},
               Button<panel::ButtonBank<panel::kButtonCount>>{model.buttons, 3},
               Button<panel::ButtonBank<panel::kButtonCount>>{model.buttons, 4},
               Button<panel::ButtonBank<panel::kButtonCount>>{model.buttons, 5}} {}

void TestScreen::build(lv_obj_t* parent) {
    comm_.create(parent, board::kDisplayWidth, ui_config::kCommBarHeight,
                 board::kDisplayHeight - ui_config::kCommBarHeight);
    for (size_t i = 0; i < panel::kButtonCount; ++i) {
        int32_t x = 0;
        int32_t y = 0;
        int32_t w = 0;
        int32_t h = 0;
        button_grid_rect(i, x, y, w, h);
        buttons_[i].create(parent, x, y, w, h);
    }
}

void TestScreen::update() {
    model_.buttons.dirty().take([this](const size_t i) { buttons_[i].update(); });
}

bool TestScreen::dirty() const {
    return model_.buttons.dirty().any();
}

bool TestScreen::tick(const int64_t timeout_us) {
    return comm_.sync_state(timeout_us);
}

} // namespace ui