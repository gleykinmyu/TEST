#pragma once

#include "modbus_map.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>

namespace panel {

struct ButtonState {
    bool enabled = true;
    bool pressed = false;
    uint8_t color_index = 0;
    uint16_t click_count = 0;
    std::string label;
};

struct ButtonSnapshot {
    bool enabled = true;
    bool pressed = false;
    uint8_t color_index = 0;
    uint16_t click_count = 0;
    char label[kLabelByteLen + 1]{};
};

class ButtonModel {
public:
    ButtonModel();

    void set_text(size_t index, const std::string& text);
    void set_enabled(size_t index, bool enabled);
    /// Returns false and leaves color unchanged if index >= 8.
    bool set_color(size_t index, uint8_t color_index);
    /// Increments counter when enabled; thread-safe.
    bool on_click(size_t index);
    /// Sets pressed when enabled (LV_EVENT_PRESSED).
    void on_pressed(size_t index);
    /// Clears pressed (LV_EVENT_RELEASED / LV_EVENT_PRESS_LOST).
    void on_released(size_t index);

    ButtonSnapshot snapshot(size_t index) const;
    std::array<ButtonSnapshot, kButtonCount> snapshot_all() const;

    uint32_t boot_id() const;
    uint16_t map_version() const { return kMapVersion; }

    /// Bumps on any user-visible field change (labels, colors, enabled).
    uint32_t ui_generation() const { return ui_generation_.load(std::memory_order_acquire); }
    void mark_ui_dirty();

    void with_lock(
        const std::function<void(std::array<ButtonState, kButtonCount>&, uint32_t& boot_id)>& fn);

private:
    static void copy_label_to_snapshot(const std::string& src, char* dst);
    void bump_ui_generation();

    mutable std::mutex mu_;
    std::atomic<uint32_t> ui_generation_{0};
    std::array<ButtonState, kButtonCount> buttons_{};
    uint32_t boot_id_ = 0;
};

} // namespace panel