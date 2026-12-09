#include "ui/led.hpp"

#include "ui/palette.h"

#include <cassert>
#include <mutex>

Led::Led(const panel::LedView& view, const size_t index) : view_(view), index_(index) {
    assert(index < view.count);
}

void Led::create(lv_obj_t* parent, const int32_t x, const int32_t y, const int32_t size) {
    obj_ = lv_led_create(parent);
    lv_obj_set_size(obj_, size, size);
    lv_obj_set_pos(obj_, x, y);
}

void Led::apply(const panel::LedDirtySnapshot& dirty) {
    const uint32_t bit = 1u << index_;
    const bool want_col = (dirty.color & bit) != 0;
    const bool want_st = (dirty.state & bit) != 0;
    if (!want_col && !want_st) {
        return;
    }

    uint16_t color = 0;
    uint16_t state = 0;

    {
        std::lock_guard lock(panel::reg_mutex);
        if (want_col) {
            color = view_.color[index_];
        }
        if (want_st) {
            state = view_.state[index_];
        }
    }

    if (want_col) {
        const uint8_t pal_idx = static_cast<uint8_t>(color % panel::kPaletteCount);
        const auto& p = panel::kPalette[pal_idx];
        lv_led_set_color(obj_, lv_color_hex((p.r << 16) | (p.g << 8) | p.b));
    }

    if (want_st) {
        if (state != 0) {
            lv_led_on(obj_);
        } else {
            lv_led_off(obj_);
        }
    }

    lv_obj_invalidate(obj_);
}

void Led::apply_all() {
    apply(panel::LedDirtySnapshot{(1u << index_), (1u << index_)});
}