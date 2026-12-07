#include "button_model.h"

#include "palette.h"
#include "utf8_label.h"

#include <cstring>
#include <random>

#if defined(APP_LVGL_NOTIFY_SYNC) && APP_LVGL_NOTIFY_SYNC
extern "C" void ui_sync_notify_generation_changed();
#endif

namespace panel {

ButtonModel::ButtonModel() {
    for (size_t i = 0; i < kButtonCount; ++i) {
        buttons_[i].enabled = true;
        buttons_[i].pressed = false;
        buttons_[i].color_index = static_cast<uint8_t>(i % kPaletteCount);
        buttons_[i].click_count = 0;
        buttons_[i].label = "Кнопка " + std::to_string(i + 1);
    }
    std::random_device rd;
    std::mt19937 gen(rd());
    boot_id_ = static_cast<uint32_t>(gen());
}

void ButtonModel::bump_ui_generation() {
    ui_generation_.fetch_add(1, std::memory_order_release);
#if defined(APP_LVGL_NOTIFY_SYNC) && APP_LVGL_NOTIFY_SYNC
    ui_sync_notify_generation_changed();
#endif
}

void ButtonModel::mark_ui_dirty() {
    bump_ui_generation();
}

void ButtonModel::copy_label_to_snapshot(const std::string& src, char* dst) {
    std::memset(dst, 0, kLabelByteLen + 1);
    const size_t n = src.size() < kLabelByteLen ? src.size() : kLabelByteLen;
    std::memcpy(dst, src.data(), n);
}

void ButtonModel::set_text(size_t index, const std::string& text) {
    if (index >= kButtonCount) {
        return;
    }
    std::lock_guard lock(mu_);
    uint8_t buf[kLabelByteLen];
    std::memset(buf, 0, sizeof(buf));
    const size_t n = text.size() < kLabelByteLen ? text.size() : kLabelByteLen;
    std::memcpy(buf, text.data(), n);
    std::string tmp = buttons_[index].label;
    if (label_apply_raw(tmp, buf) == LabelApplyResult::Ok) {
        buttons_[index].label = tmp;
        bump_ui_generation();
    }
}

void ButtonModel::set_enabled(size_t index, bool enabled) {
    if (index >= kButtonCount) {
        return;
    }
    std::lock_guard lock(mu_);
    if (buttons_[index].enabled == enabled) {
        return;
    }
    buttons_[index].enabled = enabled;
    if (!enabled) {
        buttons_[index].pressed = false;
    }
    bump_ui_generation();
}

bool ButtonModel::set_color(size_t index, uint8_t color_index) {
    if (index >= kButtonCount) {
        return false;
    }
    if (color_index >= kPaletteCount) {
        return false;
    }
    std::lock_guard lock(mu_);
    if (buttons_[index].color_index == color_index) {
        return true;
    }
    buttons_[index].color_index = color_index;
    bump_ui_generation();
    return true;
}

void ButtonModel::on_pressed(size_t index) {
    if (index >= kButtonCount) {
        return;
    }
    std::lock_guard lock(mu_);
    if (buttons_[index].enabled) {
        buttons_[index].pressed = true;
    }
}

void ButtonModel::on_released(size_t index) {
    if (index >= kButtonCount) {
        return;
    }
    std::lock_guard lock(mu_);
    buttons_[index].pressed = false;
}

bool ButtonModel::on_click(size_t index) {
    if (index >= kButtonCount) {
        return false;
    }
    std::lock_guard lock(mu_);
    if (!buttons_[index].enabled) {
        return false;
    }
    buttons_[index].click_count = static_cast<uint16_t>(buttons_[index].click_count + 1);
    bump_ui_generation();
    return true;
}

ButtonSnapshot ButtonModel::snapshot(size_t index) const {
    ButtonSnapshot out{};
    if (index >= kButtonCount) {
        return out;
    }
    std::lock_guard lock(mu_);
    out.enabled = buttons_[index].enabled;
    out.pressed = buttons_[index].pressed;
    out.color_index = buttons_[index].color_index;
    out.click_count = buttons_[index].click_count;
    copy_label_to_snapshot(buttons_[index].label, out.label);
    return out;
}

std::array<ButtonSnapshot, kButtonCount> ButtonModel::snapshot_all() const {
    std::array<ButtonSnapshot, kButtonCount> out{};
    std::lock_guard lock(mu_);
    for (size_t i = 0; i < kButtonCount; ++i) {
        out[i].enabled = buttons_[i].enabled;
        out[i].pressed = buttons_[i].pressed;
        out[i].color_index = buttons_[i].color_index;
        out[i].click_count = buttons_[i].click_count;
        copy_label_to_snapshot(buttons_[i].label, out[i].label);
    }
    return out;
}

uint32_t ButtonModel::boot_id() const {
    std::lock_guard lock(mu_);
    return boot_id_;
}

void ButtonModel::with_lock(
    const std::function<void(std::array<ButtonState, kButtonCount>&, uint32_t& boot_id)>& fn) {
    std::lock_guard lock(mu_);
    fn(buttons_, boot_id_);
}

} // namespace panel