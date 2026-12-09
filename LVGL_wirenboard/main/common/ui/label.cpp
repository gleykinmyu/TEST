#include "ui/label.hpp"

#include "mb/utf8_label.h"
#include "ui/palette.h"

LV_FONT_DECLARE(lv_font_panel_ui_20);

#include <cassert>
#include <mutex>

Label::Label(const panel::LabelView& view, const size_t index) : view_(view), index_(index) {
    assert(index < view.count);
}

void Label::create(lv_obj_t* parent, const int32_t x, const int32_t y, const int32_t w,
                   const int32_t h) {
    obj_ = lv_label_create(parent);
    lv_obj_set_size(obj_, w, h);
    lv_obj_set_pos(obj_, x, y);
    lv_label_set_long_mode(obj_, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(obj_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(obj_, &lv_font_panel_ui_20, 0);
}

void Label::apply(const panel::LabelDirtySnapshot& dirty) {
    const uint32_t bit = 1u << index_;
    const bool want_col = (dirty.color & bit) != 0;
    const bool want_txt = (dirty.text & bit) != 0;
    if (!want_col && !want_txt) {
        return;
    }

    uint16_t color = 0;
    char text[panel::kTextByteLen + 1]{};

    {
        std::lock_guard lock(panel::reg_mutex);
        if (want_col) {
            color = view_.color[index_];
        }
        if (want_txt) {
            panel::label_regs_to_cstr(view_.text[index_], text);
        }
    }

    if (want_txt) {
        lv_label_set_text(obj_, text);
        lv_obj_invalidate(obj_);
    }

    if (want_col) {
        const uint8_t pal_idx = static_cast<uint8_t>(color % panel::kPaletteCount);
        const auto& p = panel::kPalette[pal_idx];
        lv_obj_set_style_text_color(obj_, lv_color_hex((p.r << 16) | (p.g << 8) | p.b), 0);
        lv_obj_invalidate(obj_);
    }
}

void Label::apply_all() {
    apply(panel::LabelDirtySnapshot{(1u << index_), (1u << index_)});
}