#pragma once

#include <cstdint>

namespace ui_config {

inline constexpr int kLvglSyncIntervalMs = 300;
inline constexpr int kCommBarHeight = 30;
inline constexpr int kWbCommTimeoutMs = 3000;
inline constexpr int kCommandAckTimeoutMs = 2000;
inline constexpr int64_t kCommSyncMinUs = 300 * 1000;

} // namespace ui_config