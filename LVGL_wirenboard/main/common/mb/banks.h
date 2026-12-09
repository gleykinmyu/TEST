#pragma once

#include "mb/bits.h"
#include "mb/reg_format.h"
#include "mb/reg_lock.h"
#include "mb/register_map.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <mutex>
#include <cstdint>
#include <type_traits>

namespace panel {

struct ButtonDirty {
    std::atomic<uint32_t> enabled{0};
    std::atomic<uint32_t> color{0};
    std::atomic<uint32_t> label{0};
};

struct LabelDirty {
    std::atomic<uint32_t> color{0};
    std::atomic<uint32_t> text{0};
};

struct LedDirty {
    std::atomic<uint32_t> color{0};
    std::atomic<uint32_t> state{0};
};

struct ButtonDirtySnapshot {
    uint32_t enabled;
    uint32_t color;
    uint32_t label;
};

struct LabelDirtySnapshot {
    uint32_t color;
    uint32_t text;
};

struct LedDirtySnapshot {
    uint32_t color;
    uint32_t state;
};

struct ButtonView {
    size_t count;
    uint16_t* enabled;
    uint16_t* color;
    uint16_t (*label)[kTextRegCount];
    uint16_t* click_count;
    uint8_t* pressed;
    ButtonDirty* dirty;
};

struct LabelView {
    size_t count;
    uint16_t* color;
    uint16_t (*text)[kTextRegCount];
    LabelDirty* dirty;
};

struct LedView {
    size_t count;
    uint16_t* color;
    uint16_t* state;
    LedDirty* dirty;
};

ButtonDirtySnapshot take(ButtonDirty& d);
LabelDirtySnapshot take(LabelDirty& d);
LedDirtySnapshot take(LedDirty& d);

bool any(const ButtonDirty& d);
bool any(const LabelDirty& d);
bool any(const LedDirty& d);

void mark_all(ButtonDirty& d, size_t count);
void mark_all(LabelDirty& d, size_t count);
void mark_all(LedDirty& d, size_t count);

void button_press(const ButtonView& view, size_t i);
void button_release(const ButtonView& view, size_t i);
void button_click(const ButtonView& view, size_t i);
void button_enabled_written(void* view_ctx, size_t first, size_t count);

template <size_t N>
struct ButtonBank {
    static_assert(N >= 1 && N <= kMaxBankItems);

    struct Holding {
        uint16_t enabled[N];
        uint16_t color[N];
        uint16_t label[N][kTextRegCount];
    } holding{};

    uint16_t click_count[N]{};
    uint8_t pressed[discrete_storage_bytes(N)]{};
    ButtonDirty dirty{};
    ButtonView view_cache_{};

    std::array<HoldingSegment, 3> holding_segs_{};
    HoldingRegion holding_region_{};

    ButtonView view();
    bool add_to(RegisterMap& map, uint16_t holding_start, uint16_t input_start,
                uint16_t discrete_start, bool multi_numeric = true);
};

template <size_t N>
struct LabelBank {
    static_assert(N >= 1 && N <= kMaxBankItems);

    struct Holding {
        uint16_t color[N];
        uint16_t text[N][kTextRegCount];
    } holding{};

    LabelDirty dirty{};

    std::array<HoldingSegment, 2> holding_segs_{};
    HoldingRegion holding_region_{};

    LabelView view();
    bool add_to(RegisterMap& map, uint16_t holding_start, bool multi_numeric = true);
};

template <size_t N>
struct LedBank {
    static_assert(N >= 1 && N <= kMaxBankItems);

    struct Holding {
        uint16_t color[N];
        uint16_t state[N];
    } holding{};

    LedDirty dirty{};

    std::array<HoldingSegment, 2> holding_segs_{};
    HoldingRegion holding_region_{};

    LedView view();
    bool add_to(RegisterMap& map, uint16_t holding_start, bool multi_numeric = true);
};

static_assert(std::is_standard_layout_v<ButtonBank<4>::Holding>);
static_assert(sizeof(ButtonBank<4>::Holding) == (4 + 4 + 4 * kTextRegCount) * sizeof(uint16_t));

} // namespace panel

#include "mb/banks_inl.h"
