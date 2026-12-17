#pragma once

#include "mb/reg_lock.h"
#include "mb/utf8_label.h"
#include "ui/label/label_bank.h"
#include "ui/palette.h"
#include "ui/props.h"

#include "lvgl.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace ui {

void label_create_widgets(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h,
                          lv_obj_t** label_out);
void label_apply_visual(lv_obj_t* label, uint16_t color, const char* text);

template<class B>
class Label {
public:
    Label(B& bank, size_t index) : bank_(&bank), index_(index) {}

    void create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h) {
        label_create_widgets(parent, x, y, w, h, &obj_);
    }

    void update() {
        uint16_t color = 0;
        char text[panel::kTextByteLen + 1]{};
        std::array<uint16_t, panel::kTextRegs> regs{};

        {
            panel::RegGuard guard;
            color = bank_->template get<panel::Color>(index_);
            regs = bank_->template get<panel::Text>(index_);
        }
        panel::label_regs_to_display(regs.data(), panel::kTextRegs, text, sizeof text);

        label_apply_visual(obj_, color, text);
    }

    lv_obj_t* widget() const { return obj_; }

private:
    B* bank_;
    size_t index_;
    lv_obj_t* obj_ = nullptr;
};

} // namespace ui