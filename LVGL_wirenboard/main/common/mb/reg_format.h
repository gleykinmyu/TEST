#pragma once

#include <cstddef>
#include <cstdint>

namespace panel {

inline constexpr size_t kTextRegCount = 32;
inline constexpr size_t kTextByteLen = 32;
inline constexpr uint8_t kColorCount = 8;
inline constexpr uint16_t kTextWritePduLen = 70;
inline constexpr size_t kMaxBankItems = 32;

inline constexpr size_t discrete_storage_bytes(size_t bits) {
    return bits / 8 + 2;
}

inline constexpr size_t discrete_registered_bytes(size_t bits) {
    return (bits + 7) / 8;
}

} // namespace panel