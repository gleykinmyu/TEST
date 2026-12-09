#pragma once

#include <cstddef>
#include <cstdint>

namespace panel {

enum class AreaType : uint8_t { Holding, Input, Discrete };

using WriteSink = void (*)(void* ctx, uint16_t rel, uint16_t qty);

struct AreaSpec {
    AreaType type;
    uint16_t start;
    uint16_t count;
    void* mem;
    WriteSink sink;
    void* ctx;
};

class AreaTable {
public:
    static constexpr size_t kMaxAreas = 16;

    bool validate(const AreaSpec* specs, size_t n) const;
    void add(const AreaSpec* specs, size_t n);
    uint8_t check_discrete_read(uint16_t start, uint16_t qty) const;
    bool route_holding_write(uint16_t start, uint16_t qty) const;
    void clear();
    size_t size() const { return count_; }

private:
    struct Entry {
        AreaType type;
        uint16_t start;
        uint16_t count;
        WriteSink sink;
        void* ctx;
    };

    static bool ranges_touch_or_overlap(uint32_t a_start, uint32_t a_span, uint32_t b_start,
                                      uint32_t b_span);

    Entry entries_[kMaxAreas]{};
    size_t count_{0};
};

inline constexpr size_t discrete_registered_bytes(size_t bits) {
    return (bits + 7) / 8;
}

inline constexpr size_t discrete_storage_bytes(size_t bits) {
    return bits / 8 + 2;
}

uint8_t check_fc16_frame(const uint8_t* pdu, uint16_t len);

} // namespace panel