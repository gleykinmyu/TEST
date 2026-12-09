#pragma once

#include <cstddef>
#include <cstdint>

namespace panel {

inline bool get_bit(const uint8_t* bits, size_t index) {
    return (bits[index / 8] & static_cast<uint8_t>(1u << (index % 8))) != 0;
}

inline void set_bit(uint8_t* bits, size_t index, bool value) {
    const uint8_t mask = static_cast<uint8_t>(1u << (index % 8));
    if (value) {
        bits[index / 8] |= mask;
    } else {
        bits[index / 8] &= static_cast<uint8_t>(~mask);
    }
}

} // namespace panel