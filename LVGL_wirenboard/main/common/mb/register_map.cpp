#include "mb/register_map.h"

#include "mb/utf8_label.h"

#include <cstring>

namespace panel {

namespace {

uint16_t read_u16_be(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

void write_u16_be(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v >> 8);
    p[1] = static_cast<uint8_t>(v & 0xFF);
}

uint32_t discrete_coverage_bits(uint16_t bits) {
    return static_cast<uint32_t>(discrete_registered_bytes(bits)) * 8u;
}

} // namespace

uint16_t RegisterMap::segment_span_regs(const HoldingSegment& seg) {
    if (seg.kind == SegKind::Text) {
        return static_cast<uint16_t>(seg.items * kTextRegCount);
    }
    return seg.items;
}

const HoldingSegment* RegisterMap::find_segment_at(const HoldingRegion& region, uint16_t rel_off,
                                                 uint16_t* seg_rel) {
    for (size_t i = 0; i < region.nsegs; ++i) {
        const HoldingSegment& seg = region.segs[i];
        const uint16_t span = segment_span_regs(seg);
        if (rel_off < seg.offset + span) {
            *seg_rel = static_cast<uint16_t>(rel_off - seg.offset);
            return &seg;
        }
    }
    return nullptr;
}

bool RegisterMap::segments_cover(const HoldingRegion& region) {
    if (region.nsegs == 0 || region.count == 0) {
        return false;
    }
    uint16_t expected = 0;
    for (size_t i = 0; i < region.nsegs; ++i) {
        const HoldingSegment& seg = region.segs[i];
        if (seg.offset != expected) {
            return false;
        }
        if (seg.items == 0) {
            return false;
        }
        if (seg.kind != SegKind::Reserved && seg.items > kMaxBankItems) {
            return false;
        }
        const uint16_t span = segment_span_regs(seg);
        if (span == 0) {
            return false;
        }
        expected = static_cast<uint16_t>(expected + span);
    }
    return expected == region.count;
}

bool RegisterMap::holdings_overlap(uint16_t a_start, uint16_t a_count, uint16_t b_start,
                                   uint16_t b_count) {
    const uint32_t a_end = static_cast<uint32_t>(a_start) + a_count;
    const uint32_t b_end = static_cast<uint32_t>(b_start) + b_count;
    return a_start < b_end && b_start < a_end;
}

bool RegisterMap::discretes_overlap(uint16_t a_start, uint16_t a_bits, uint16_t b_start,
                                    uint16_t b_bits) {
    const uint32_t a_cov = discrete_coverage_bits(a_bits);
    const uint32_t b_cov = discrete_coverage_bits(b_bits);
    const uint32_t a_end = static_cast<uint32_t>(a_start) + a_cov;
    const uint32_t b_end = static_cast<uint32_t>(b_start) + b_cov;
    return a_start < b_end && b_start < a_end;
}

bool RegisterMap::add_holding(const HoldingRegion& region) {
    if (region.mem == nullptr || region.count == 0 || region.segs == nullptr || region.nsegs == 0) {
        return false;
    }
    if (static_cast<uint32_t>(region.start) + region.count > 65536u) {
        return false;
    }
    if (!segments_cover(region)) {
        return false;
    }
    for (size_t i = 0; i < n_holding_; ++i) {
        const HoldingRegion& other = holdings_[i];
        if (holdings_overlap(region.start, region.count, other.start, other.count)) {
            return false;
        }
    }
    if (n_holding_ >= kMaxRegions) {
        return false;
    }
    holdings_[n_holding_++] = region;
    return true;
}

bool RegisterMap::add_input(const InputRegion& region) {
    if (region.mem == nullptr || region.count == 0) {
        return false;
    }
    if (static_cast<uint32_t>(region.start) + region.count > 65536u) {
        return false;
    }
    for (size_t i = 0; i < n_input_; ++i) {
        const InputRegion& other = inputs_[i];
        if (holdings_overlap(region.start, region.count, other.start, other.count)) {
            return false;
        }
    }
    if (n_input_ >= kMaxRegions) {
        return false;
    }
    inputs_[n_input_++] = region;
    return true;
}

bool RegisterMap::add_discrete(const DiscreteRegion& region) {
    if (region.mem == nullptr || region.bits == 0) {
        return false;
    }
    if (region.mem_bytes < discrete_storage_bytes(region.bits)) {
        return false;
    }
    if (static_cast<uint32_t>(region.start) + region.bits > 65536u) {
        return false;
    }
    for (size_t i = 0; i < n_discrete_; ++i) {
        const DiscreteRegion& other = discretes_[i];
        if (discretes_overlap(region.start, region.bits, other.start, other.bits)) {
            return false;
        }
    }
    if (n_discrete_ >= kMaxRegions) {
        return false;
    }
    discretes_[n_discrete_++] = region;
    return true;
}

const HoldingRegion* RegisterMap::holding_at(size_t index) const {
    return index < n_holding_ ? &holdings_[index] : nullptr;
}

const InputRegion* RegisterMap::input_at(size_t index) const {
    return index < n_input_ ? &inputs_[index] : nullptr;
}

const DiscreteRegion* RegisterMap::discrete_at(size_t index) const {
    return index < n_discrete_ ? &discretes_[index] : nullptr;
}

const HoldingRegion* RegisterMap::find_holding(uint16_t start, uint16_t qty) const {
    if (qty == 0) {
        return nullptr;
    }
    const uint32_t end = static_cast<uint32_t>(start) + qty;
    if (end > 65536u) {
        return nullptr;
    }
    for (size_t i = 0; i < n_holding_; ++i) {
        const HoldingRegion& r = holdings_[i];
        const uint32_t r_end = static_cast<uint32_t>(r.start) + r.count;
        if (start >= r.start && end <= r_end) {
            return &r;
        }
    }
    return nullptr;
}

const InputRegion* RegisterMap::find_input(uint16_t start, uint16_t qty) const {
    if (qty == 0) {
        return nullptr;
    }
    const uint32_t end = static_cast<uint32_t>(start) + qty;
    if (end > 65536u) {
        return nullptr;
    }
    for (size_t i = 0; i < n_input_; ++i) {
        const InputRegion& r = inputs_[i];
        const uint32_t r_end = static_cast<uint32_t>(r.start) + r.count;
        if (start >= r.start && end <= r_end) {
            return &r;
        }
    }
    return nullptr;
}

const DiscreteRegion* RegisterMap::find_discrete(uint16_t start, uint16_t qty) const {
    if (qty == 0) {
        return nullptr;
    }
    const uint32_t end = static_cast<uint32_t>(start) + qty;
    if (end > 65536u) {
        return nullptr;
    }
    for (size_t i = 0; i < n_discrete_; ++i) {
        const DiscreteRegion& r = discretes_[i];
        const uint16_t rel = static_cast<uint16_t>(start - r.start);
        if (start >= r.start && rel + qty <= r.bits) {
            return &r;
        }
    }
    return nullptr;
}

uint8_t RegisterMap::check_read_holding(const uint8_t* pdu, uint16_t len) const {
    if (len != 5) {
        return 0;
    }
    const uint16_t start = read_u16_be(pdu + 1);
    const uint16_t qty = read_u16_be(pdu + 3);
    if (qty == 0) {
        return 0x02;
    }
    if (qty > 125) {
        return 0;
    }
    if (find_holding(start, qty) == nullptr) {
        return 0x02;
    }
    return 0;
}

uint8_t RegisterMap::check_read_input(const uint8_t* pdu, uint16_t len) const {
    if (len != 5) {
        return 0;
    }
    const uint16_t start = read_u16_be(pdu + 1);
    const uint16_t qty = read_u16_be(pdu + 3);
    if (qty == 0) {
        return 0x02;
    }
    if (qty > 125) {
        return 0;
    }
    if (find_input(start, qty) == nullptr) {
        return 0x02;
    }
    return 0;
}

uint8_t RegisterMap::check_read_discrete(const uint8_t* pdu, uint16_t len) const {
    if (len != 5) {
        return 0;
    }
    const uint16_t start = read_u16_be(pdu + 1);
    const uint16_t qty = read_u16_be(pdu + 3);
    if (qty == 0 || qty > 125) {
        return 0x03;
    }
    if (find_discrete(start, qty) == nullptr) {
        return 0x02;
    }
    return 0;
}

uint8_t RegisterMap::prepare_write_single(uint8_t* pdu, uint16_t len, WriteCtx& ctx) const {
    ctx = WriteCtx{};
    if (len != 5) {
        return 0;
    }
    const uint16_t reg = read_u16_be(pdu + 1);
    const uint16_t value = read_u16_be(pdu + 3);
    const HoldingRegion* region = find_holding(reg, 1);
    if (region == nullptr) {
        return 0x02;
    }
    const uint16_t rel = static_cast<uint16_t>(reg - region->start);
    uint16_t seg_rel = 0;
    const HoldingSegment* seg = find_segment_at(*region, rel, &seg_rel);
    if (seg == nullptr) {
        return 0x02;
    }
    const SegKind kind = seg->kind;
    if (kind == SegKind::Text || kind == SegKind::Reserved) {
        return 0x02;
    }
    if (kind == SegKind::ColorIndex) {
        if (value >= kColorCount) {
            return 0x03;
        }
    } else if (kind == SegKind::Flag) {
        const uint16_t norm = value != 0 ? static_cast<uint16_t>(1) : static_cast<uint16_t>(0);
        write_u16_be(pdu + 3, norm);
    }
    ctx.region = region;
    ctx.start = reg;
    ctx.qty = 1;
    ctx.orig = value;
    ctx.rewritten_qty = false;
    ctx.single = true;
    ctx.active = true;
    return 0;
}

uint8_t RegisterMap::prepare_write_multiple(uint8_t* pdu, uint16_t& len, WriteCtx& ctx) const {
    ctx = WriteCtx{};
    if (len < 6) {
        return 0;
    }
    const uint16_t start = read_u16_be(pdu + 1);
    const uint16_t qty = read_u16_be(pdu + 3);
    const uint8_t byte_count = pdu[5];
    if (qty < 1 || qty > 123 || byte_count != qty * 2) {
        return 0;
    }
    if (len < static_cast<uint16_t>(6 + byte_count)) {
        return 0x03;
    }

    const HoldingRegion* region = find_holding(start, 1);
    if (region == nullptr) {
        return 0x02;
    }
    const uint16_t rel = static_cast<uint16_t>(start - region->start);
    uint16_t seg_rel = 0;
    const HoldingSegment* seg = find_segment_at(*region, rel, &seg_rel);
    if (seg == nullptr) {
        return 0x02;
    }

    if (seg->kind == SegKind::Text) {
        if (seg_rel % kTextRegCount != 0 || qty > kTextRegCount) {
            return 0x03;
        }
        uint8_t work[kTextByteLen]{};
        const uint8_t* src = pdu + 6;
        for (uint16_t i = 0; i < qty; ++i) {
            work[i] = static_cast<uint8_t>(src[i * 2 + 1]);
        }
        if (qty < kTextRegCount) {
            std::memset(work + qty, 0, kTextByteLen - qty);
        }
        if (!utf8_valid(work, kTextByteLen)) {
            return 0x03;
        }
        for (size_t i = 0; i < kTextByteLen; ++i) {
            if (work[i] == 0x00) {
                if (i + 1 < kTextByteLen) {
                    std::memset(work + i + 1, 0, kTextByteLen - i - 1);
                }
                break;
            }
        }
        ctx.orig = qty;
        write_u16_be(pdu + 3, static_cast<uint16_t>(kTextRegCount));
        pdu[5] = static_cast<uint8_t>(kTextRegCount * 2);
        uint8_t* dst = pdu + 6;
        for (size_t i = 0; i < kTextRegCount; ++i) {
            dst[i * 2] = 0;
            dst[i * 2 + 1] = work[i];
        }
        len = kTextWritePduLen;
        ctx.region = region;
        ctx.start = start;
        ctx.qty = static_cast<uint16_t>(kTextRegCount);
        ctx.rewritten_qty = true;
        ctx.single = false;
        ctx.active = true;
        return 0;
    }

    if (seg->kind == SegKind::Reserved) {
        return 0x02;
    }

    if (!region->multi_numeric) {
        return 0x02;
    }
    if (static_cast<uint32_t>(rel) + qty > region->count) {
        return 0x02;
    }

  {
        const uint16_t rel_end = static_cast<uint16_t>(rel + qty);
        for (uint16_t off = rel; off < rel_end; ++off) {
            uint16_t inner_rel = 0;
            const HoldingSegment* s = find_segment_at(*region, off, &inner_rel);
            if (s == nullptr || s->kind == SegKind::Text || s->kind == SegKind::Reserved) {
                return 0x02;
            }
        }
    }

    uint8_t* values = pdu + 6;
    for (uint16_t i = 0; i < qty; ++i) {
        const uint16_t reg_off = static_cast<uint16_t>(rel + i);
        uint16_t inner_rel = 0;
        const HoldingSegment* s = find_segment_at(*region, reg_off, &inner_rel);
        uint16_t v = read_u16_be(values + i * 2);
        if (s->kind == SegKind::ColorIndex) {
            if (v >= kColorCount) {
                return 0x03;
            }
        } else if (s->kind == SegKind::Flag) {
            v = v != 0 ? static_cast<uint16_t>(1) : static_cast<uint16_t>(0);
            write_u16_be(values + i * 2, v);
        }
    }

    ctx.region = region;
    ctx.start = start;
    ctx.qty = qty;
    ctx.orig = qty;
    ctx.rewritten_qty = false;
    ctx.single = false;
    ctx.active = true;
    return 0;
}

void RegisterMap::restore_response(uint8_t* pdu, const WriteCtx& ctx) const {
    if (!ctx.active) {
        return;
    }
    if (ctx.single) {
        write_u16_be(pdu + 3, ctx.orig);
    } else if (ctx.rewritten_qty) {
        write_u16_be(pdu + 3, ctx.orig);
    }
}

void RegisterMap::mark_dirty(const HoldingRegion& region, uint16_t rel_start,
                             uint16_t rel_end) const {
    for (size_t si = 0; si < region.nsegs; ++si) {
        const HoldingSegment& seg = region.segs[si];
        if (seg.dirty == nullptr) {
            continue;
        }
        const uint16_t span = segment_span_regs(seg);
        const uint16_t seg_b = seg.offset;
        const uint16_t seg_e = static_cast<uint16_t>(seg.offset + span);
        if (rel_end <= seg_b || rel_start >= seg_e) {
            continue;
        }
        const uint16_t hit_b = rel_start > seg_b ? rel_start : seg_b;
        const uint16_t hit_e = rel_end < seg_e ? rel_end : seg_e;
        if (seg.kind == SegKind::Text) {
            const uint16_t elem0 =
                static_cast<uint16_t>((hit_b - seg_b) / kTextRegCount);
            const uint16_t elem1 =
                static_cast<uint16_t>((hit_e - seg_b + kTextRegCount - 1) / kTextRegCount);
            for (uint16_t e = elem0; e < elem1; ++e) {
                const uint32_t mask = 1u << e;
                seg.dirty->fetch_or(mask, std::memory_order_release);
            }
        } else {
            const uint16_t elem0 = static_cast<uint16_t>(hit_b - seg_b);
            const uint16_t elem1 = static_cast<uint16_t>(hit_e - seg_b);
            for (uint16_t e = elem0; e < elem1; ++e) {
                const uint32_t mask = 1u << e;
                seg.dirty->fetch_or(mask, std::memory_order_release);
            }
        }
    }
}

void RegisterMap::apply_segment_hooks(const HoldingRegion& region, uint16_t rel_start,
                                      uint16_t rel_end) const {
    for (size_t si = 0; si < region.nsegs; ++si) {
        const HoldingSegment& seg = region.segs[si];
        if (seg.on_write == nullptr) {
            continue;
        }
        const uint16_t span = segment_span_regs(seg);
        const uint16_t seg_b = seg.offset;
        const uint16_t seg_e = static_cast<uint16_t>(seg.offset + span);
        if (rel_end <= seg_b || rel_start >= seg_e) {
            continue;
        }
        const uint16_t hit_b = rel_start > seg_b ? rel_start : seg_b;
        const uint16_t hit_e = rel_end < seg_e ? rel_end : seg_e;
        const uint16_t first = static_cast<uint16_t>(hit_b - seg_b);
        const uint16_t count = static_cast<uint16_t>(hit_e - hit_b);
        seg.on_write(seg.hook_ctx, first, count);
    }
}

void RegisterMap::commit_write(const WriteCtx& ctx) const {
    if (!ctx.active || ctx.region == nullptr) {
        return;
    }
    const uint16_t rel = static_cast<uint16_t>(ctx.start - ctx.region->start);
    const uint16_t rel_end = static_cast<uint16_t>(rel + ctx.qty);
    mark_dirty(*ctx.region, rel, rel_end);
    apply_segment_hooks(*ctx.region, rel, rel_end);
}

} // namespace panel