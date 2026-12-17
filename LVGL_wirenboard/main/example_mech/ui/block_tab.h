#pragma once

#include "block_header.h"
#include "motor_card.h"

#include "lvgl.h"

#include <cstddef>
#include <cstdint>

namespace ui {

class BlockTab {
public:
    void create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h,
                const char* header_title, BlockPowerControl* header_power, MotorCard* motors,
                const size_t* motor_indices, size_t motor_count,
                BlockPowerControl* const* per_card_power = nullptr);

    void set_visible(bool visible);
    void update();
    void set_stale(bool stale);

private:
    lv_obj_t* container_ = nullptr;
    BlockHeader header_;
    size_t motor_count_ = 0;
    const size_t* motor_indices_ = nullptr;
    MotorCard* motors_ = nullptr;
    BlockPowerControl* header_power_ = nullptr;
    BlockPowerControl* const* per_card_power_ = nullptr;
};

} // namespace ui