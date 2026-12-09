#pragma once

#include "mb/reg_format.h"

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace panel {

enum class SegKind : uint8_t { Flag, ColorIndex, Text, Reserved };

using WriteHook = void (*)(void* ctx, size_t first, size_t count);

struct HoldingSegment {
    uint16_t offset;
    uint16_t items;
    SegKind kind;
    std::atomic<uint32_t>* dirty;
    WriteHook on_write;
    void* hook_ctx;
};

struct HoldingRegion {
    uint16_t start;
    uint16_t count;
    uint16_t* mem;
    const HoldingSegment* segs;
    size_t nsegs;
    bool multi_numeric;
};

struct InputRegion {
    uint16_t start;
    uint16_t count;
    uint16_t* mem;
};

struct DiscreteRegion {
    uint16_t start;
    uint16_t bits;
    uint8_t* mem;
    size_t mem_bytes;
};

struct WriteCtx {
    const HoldingRegion* region;
    uint16_t start;
    uint16_t qty;
    uint16_t orig;
    bool rewritten_qty;
    bool single;
    bool active;
};

class RegisterMap {
public:
    bool add_holding(const HoldingRegion& region);
    bool add_input(const InputRegion& region);
    bool add_discrete(const DiscreteRegion& region);

    size_t holding_count() const { return n_holding_; }
    size_t input_count() const { return n_input_; }
    size_t discrete_count() const { return n_discrete_; }

    const HoldingRegion* holding_at(size_t index) const;
    const InputRegion* input_at(size_t index) const;
    const DiscreteRegion* discrete_at(size_t index) const;

    const HoldingRegion* find_holding(uint16_t start, uint16_t qty) const;
    const InputRegion* find_input(uint16_t start, uint16_t qty) const;
    const DiscreteRegion* find_discrete(uint16_t start, uint16_t qty) const;

    uint8_t check_read_holding(const uint8_t* pdu, uint16_t len) const;
    uint8_t check_read_input(const uint8_t* pdu, uint16_t len) const;
    uint8_t check_read_discrete(const uint8_t* pdu, uint16_t len) const;

    uint8_t prepare_write_single(uint8_t* pdu, uint16_t len, WriteCtx& ctx) const;
    uint8_t prepare_write_multiple(uint8_t* pdu, uint16_t& len, WriteCtx& ctx) const;
    void restore_response(uint8_t* pdu, const WriteCtx& ctx) const;
    void commit_write(const WriteCtx& ctx) const;

private:
    static constexpr size_t kMaxRegions = 8;

    static uint16_t segment_span_regs(const HoldingSegment& seg);
    static const HoldingSegment* find_segment_at(const HoldingRegion& region, uint16_t rel_off,
                                                 uint16_t* seg_rel);

    static bool segments_cover(const HoldingRegion& region);
    static bool holdings_overlap(uint16_t a_start, uint16_t a_count, uint16_t b_start,
                                 uint16_t b_count);
    static bool discretes_overlap(uint16_t a_start, uint16_t a_bits, uint16_t b_start,
                                  uint16_t b_bits);

    void apply_segment_hooks(const HoldingRegion& region, uint16_t rel_start, uint16_t rel_end) const;
    void mark_dirty(const HoldingRegion& region, uint16_t rel_start, uint16_t rel_end) const;

    HoldingRegion holdings_[kMaxRegions]{};
    InputRegion inputs_[kMaxRegions]{};
    DiscreteRegion discretes_[kMaxRegions]{};
    size_t n_holding_{0};
    size_t n_input_{0};
    size_t n_discrete_{0};
};

} // namespace panel