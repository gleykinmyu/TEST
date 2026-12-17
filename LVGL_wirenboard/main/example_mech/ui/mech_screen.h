#pragma once

#include "block_power_control.h"
#include "block_tab.h"
#include "command_ack_tracker.h"
#include "global_status_bar.h"
#include "mech_model.h"
#include "motor_card.h"
#include "tab_navigation.h"

#include "lvgl.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace ui {

class MechScreen {
public:
    explicit MechScreen(panel::MechModel& model);

    void build(lv_obj_t* parent);
    void update();
    bool dirty() const;
    bool tick(int64_t timeout_us);

private:
    void show_tab(int tab_index);
    void apply_comm_stale(bool stale);

    panel::MechModel& model_;
    TabNavigation tabs_;
    BlockTab tab0_;
    BlockTab tab1_;
    BlockTab tab2_;
    GlobalStatusBar status_;
    CommandAckTracker ack_;
    bool comm_stale_ = false;

    std::array<MotorCard, panel::kMotorCount> motors_;
    std::array<BlockPowerControl, panel::kBlockCount> powers_;
    std::array<BlockPowerControl*, 3> tab2_powers_{};

};

inline constexpr size_t kTab0Motors[] = {0, 1, 2, 3, 4, 5};
inline constexpr size_t kTab1Motors[] = {6, 7};
inline constexpr size_t kTab2Motors[] = {8, 9, 10};

using MechanicalControlScreen = MechScreen;

} // namespace ui