#pragma once

#include <cstdint>

namespace ui {

inline constexpr int32_t kMotorCardW = 126;
inline constexpr int32_t kMotorCardH = 340;
inline constexpr int32_t kShanketCardW = 240;
inline constexpr int32_t kDirBtnW = 100;
inline constexpr int32_t kDirBtnH = 70;
inline constexpr int32_t kLimitRowH = 28;
inline constexpr int32_t kTabH = 48;
inline constexpr int32_t kStatusH = 36;
// Extra space under a shanket power block before the name and direction buttons.
inline constexpr int32_t kShanketPowerToDirGap = 24;
inline constexpr int32_t kPowerBtnW = 72;
inline constexpr int32_t kPowerBtnH = 36;
inline constexpr int32_t kPowerLedSize = 28;
inline constexpr int32_t kCardGap = 6;
inline constexpr int32_t kContentPad = 12;

inline constexpr uint32_t kScreenBg = 0x1A1D23;
inline constexpr uint32_t kCardBg = 0x2B2F36;
inline constexpr uint32_t kCardBorder = 0x8A9099;
inline constexpr int32_t kCardBorderW = 2;

inline constexpr uint32_t kLimitWarnColor = 0xFF9800;
inline constexpr uint32_t kLimitErrorColor = 0xF44336;

} // namespace ui