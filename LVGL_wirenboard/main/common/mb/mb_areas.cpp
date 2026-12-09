#include "mb/mb_areas.h"

namespace panel {

namespace {

uint32_t area_span_regs(AreaType type, uint16_t count) {
    if (type == AreaType::Discrete) {
        return static_cast<uint32_t>(discrete_registered_bytes(count)) * 8u;
    }
    return count;
}

} // namespace

bool AreaTable::ranges_touch_or_overlap(uint32_t a_start, uint32_t a_span, uint32_t b_start,
                                        uint32_t b_span) {
    const uint32_t a_end = a_start + a_span;
    const uint32_t b_end = b_start + b_span;
    return !(a_end < b_start || b_end < a_start);
}

bool AreaTable::validate(const AreaSpec* specs, size_t n) const {
    if (n == 0 || count_ + n > kMaxAreas) {
        return false;
    }
    for (size_t i = 0; i < n; ++i) {
        const AreaSpec& s = specs[i];
        if (s.count == 0 || s.mem == nullptr) {
            return false;
        }
        const uint32_t span = area_span_regs(s.type, s.count);
        if (static_cast<uint32_t>(s.start) + span > 0x10000u) {
            return false;
        }
        for (size_t j = 0; j < count_; ++j) {
            const Entry& e = entries_[j];
            if (e.type != s.type) {
                continue;
            }
            const uint32_t espan = area_span_regs(e.type, e.count);
            if (ranges_touch_or_overlap(s.start, span, e.start, espan)) {
                return false;
            }
        }
        for (size_t j = i + 1; j < n; ++j) {
            const AreaSpec& o = specs[j];
            if (o.type != s.type) {
                continue;
            }
            const uint32_t ospan = area_span_regs(o.type, o.count);
            if (ranges_touch_or_overlap(s.start, span, o.start, ospan)) {
                return false;
            }
        }
    }
    return true;
}

void AreaTable::add(const AreaSpec* specs, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        const AreaSpec& s = specs[i];
        entries_[count_++] = Entry{s.type, s.start, s.count, s.sink, s.ctx};
    }
}

uint8_t AreaTable::check_discrete_read(uint16_t start, uint16_t qty) const {
    if (qty == 0 || qty > 125) {
        return 0x03;
    }
    const uint32_t end = static_cast<uint32_t>(start) + qty;
    if (end > 0x10000u) {
        return 0x02;
    }
    for (size_t i = 0; i < count_; ++i) {
        const Entry& e = entries_[i];
        if (e.type != AreaType::Discrete) {
            continue;
        }
        if (start < e.start) {
            continue;
        }
        const uint16_t rel = static_cast<uint16_t>(start - e.start);
        if (static_cast<uint32_t>(rel) + qty <= e.count) {
            return 0;
        }
    }
    return 0x02;
}

bool AreaTable::route_holding_write(uint16_t start, uint16_t qty) const {
    if (qty == 0) {
        return false;
    }
    const uint32_t range_end = static_cast<uint32_t>(start) + qty;
    if (range_end > 0x10000u) {
        return false;
    }
    for (size_t i = 0; i < count_; ++i) {
        const Entry& e = entries_[i];
        if (e.type != AreaType::Holding || e.sink == nullptr) {
            continue;
        }
        if (start < e.start) {
            continue;
        }
        const uint16_t rel = static_cast<uint16_t>(start - e.start);
        if (static_cast<uint32_t>(rel) + qty <= e.count) {
            e.sink(e.ctx, rel, qty);
            return true;
        }
    }
    return false;
}

void AreaTable::clear() {
    count_ = 0;
}

uint8_t check_fc16_frame(const uint8_t* pdu, uint16_t len) {
    if (len < 6) {
        return 0x03;
    }
    const uint16_t qty = static_cast<uint16_t>((static_cast<uint16_t>(pdu[3]) << 8) | pdu[4]);
    const uint8_t byte_count = pdu[5];
    if (qty < 1 || qty > 123 || byte_count != qty * 2) {
        return 0x03;
    }
    if (len != static_cast<uint16_t>(6 + byte_count)) {
        return 0x03;
    }
    return 0;
}

} // namespace panel