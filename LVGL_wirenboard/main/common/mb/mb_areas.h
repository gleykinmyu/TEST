#pragma once

#include <cstddef>
#include <cstdint>

namespace panel {

enum class AreaType : uint8_t { Holding, Input, Discrete, Coils };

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
    const AreaSpec* find(AreaType type, uint16_t addr, uint16_t count) const;
    size_t size() const { return count_; }

private:
    static bool ranges_touch_or_overlap(uint32_t a_start, uint32_t a_span, uint32_t b_start,
                                      uint32_t b_span);
    static bool valid_type(AreaType type);

    AreaSpec entries_[kMaxAreas]{};
    size_t count_{0};
};

inline constexpr size_t bit_storage_bytes(size_t bits) {
    return (bits + 7) / 8;
}

} // namespace panel