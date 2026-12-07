#include "button_model.h"

#include <array>
#include <cassert>
#include <cstdint>

int run_button_model_tests() {
    panel::ButtonModel m;
    assert(m.on_click(0));
    assert(m.snapshot(0).click_count == 1);
    m.set_enabled(0, false);
    assert(!m.on_click(0));
    assert(m.snapshot(0).click_count == 1);

    m.with_lock([&](std::array<panel::ButtonState, panel::kButtonCount>& st, uint32_t&) {
        st[0].click_count = 0xFFFF;
    });
    assert(m.on_click(1));
    m.set_enabled(1, true);
    m.with_lock([&](std::array<panel::ButtonState, panel::kButtonCount>& st, uint32_t&) {
        st[1].click_count = 0xFFFF;
    });
    assert(m.on_click(1));
    assert(m.snapshot(1).click_count == 0);

    assert(!m.set_color(0, 99));
    assert(m.set_color(0, 3));
    assert(m.snapshot(0).color_index == 3);

    m.on_pressed(2);
    assert(m.snapshot(2).pressed);
    m.on_released(2);
    assert(!m.snapshot(2).pressed);

    m.on_pressed(2);
    m.set_enabled(2, false);
    assert(!m.snapshot(2).pressed);
    m.set_enabled(2, true);
    m.on_pressed(2);
    assert(m.snapshot(2).pressed);
    assert(m.on_click(2));
    assert(m.snapshot(2).click_count == 1);
    return 0;
}