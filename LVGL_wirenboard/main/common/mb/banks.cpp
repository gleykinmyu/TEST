#include "mb/banks.h"

#include <mutex>

namespace panel {

ButtonDirtySnapshot take(ButtonDirty& d) {
    return ButtonDirtySnapshot{d.enabled.exchange(0, std::memory_order_acq_rel),
                               d.color.exchange(0, std::memory_order_acq_rel),
                               d.label.exchange(0, std::memory_order_acq_rel)};
}

LabelDirtySnapshot take(LabelDirty& d) {
    return LabelDirtySnapshot{d.color.exchange(0, std::memory_order_acq_rel),
                              d.text.exchange(0, std::memory_order_acq_rel)};
}

LedDirtySnapshot take(LedDirty& d) {
    return LedDirtySnapshot{d.color.exchange(0, std::memory_order_acq_rel),
                            d.state.exchange(0, std::memory_order_acq_rel)};
}

bool any(const ButtonDirty& d) {
    return d.enabled.load(std::memory_order_relaxed) != 0 ||
           d.color.load(std::memory_order_relaxed) != 0 ||
           d.label.load(std::memory_order_relaxed) != 0;
}

bool any(const LabelDirty& d) {
    return d.color.load(std::memory_order_relaxed) != 0 ||
           d.text.load(std::memory_order_relaxed) != 0;
}

bool any(const LedDirty& d) {
    return d.color.load(std::memory_order_relaxed) != 0 ||
           d.state.load(std::memory_order_relaxed) != 0;
}

void mark_all(ButtonDirty& d, size_t count) {
    const uint32_t mask = count >= 32 ? 0xFFFFFFFFu : ((1u << count) - 1u);
    d.enabled.fetch_or(mask, std::memory_order_relaxed);
    d.color.fetch_or(mask, std::memory_order_relaxed);
    d.label.fetch_or(mask, std::memory_order_relaxed);
}

void mark_all(LabelDirty& d, size_t count) {
    const uint32_t mask = count >= 32 ? 0xFFFFFFFFu : ((1u << count) - 1u);
    d.color.fetch_or(mask, std::memory_order_relaxed);
    d.text.fetch_or(mask, std::memory_order_relaxed);
}

void mark_all(LedDirty& d, size_t count) {
    const uint32_t mask = count >= 32 ? 0xFFFFFFFFu : ((1u << count) - 1u);
    d.color.fetch_or(mask, std::memory_order_relaxed);
    d.state.fetch_or(mask, std::memory_order_relaxed);
}

void button_press(const ButtonView& view, size_t i) {
    if (i >= view.count) {
        return;
    }
    std::lock_guard<RegMutex> lock(reg_mutex);
    if (view.enabled[i] != 0) {
        set_bit(view.pressed, i, true);
    }
}

void button_release(const ButtonView& view, size_t i) {
    if (i >= view.count) {
        return;
    }
    std::lock_guard<RegMutex> lock(reg_mutex);
    set_bit(view.pressed, i, false);
}

void button_click(const ButtonView& view, size_t i) {
    if (i >= view.count) {
        return;
    }
    std::lock_guard<RegMutex> lock(reg_mutex);
    if (view.enabled[i] != 0) {
        view.click_count[i] =
            static_cast<uint16_t>(view.click_count[i] + static_cast<uint16_t>(1));
    }
}

void button_enabled_written(void* view_ctx, size_t first, size_t count) {
    auto* view = static_cast<ButtonView*>(view_ctx);
    if (view == nullptr) {
        return;
    }
    std::lock_guard<RegMutex> lock(reg_mutex);
    const size_t end = first + count;
    for (size_t i = first; i < end && i < view->count; ++i) {
        if (view->enabled[i] == 0) {
            set_bit(view->pressed, i, false);
        }
    }
}

} // namespace panel