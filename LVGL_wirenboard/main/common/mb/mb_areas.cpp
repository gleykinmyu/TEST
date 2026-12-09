#include "mb/mb_areas.h"

namespace panel {

bool AreaTable::valid_type(AreaType type) {
    switch (type) {
    case AreaType::Holding:
    case AreaType::Input:
    case AreaType::Discrete:
    case AreaType::Coils:
        return true;
    }
    return false;
}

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
        if (!valid_type(s.type) || s.count == 0 || s.mem == nullptr) {
            return false;
        }
        const uint32_t span = s.count;
        if (static_cast<uint32_t>(s.start) + span > 0x10000u) {
            return false;
        }
        for (size_t j = 0; j < count_; ++j) {
            const AreaSpec& e = entries_[j];
            if (e.type != s.type) {
                continue;
            }
            if (ranges_touch_or_overlap(s.start, span, e.start, e.count)) {
                return false;
            }
        }
        for (size_t j = i + 1; j < n; ++j) {
            const AreaSpec& o = specs[j];
            if (o.type != s.type) {
                continue;
            }
            if (ranges_touch_or_overlap(s.start, span, o.start, o.count)) {
                return false;
            }
        }
    }
    return true;
}

void AreaTable::add(const AreaSpec* specs, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        entries_[count_++] = specs[i];
    }
}

const AreaSpec* AreaTable::find(AreaType type, uint16_t addr, uint16_t count) const {
    if (count == 0) {
        return nullptr;
    }
    if (static_cast<uint32_t>(addr) + count > 0x10000u) {
        return nullptr;
    }
    for (size_t i = 0; i < count_; ++i) {
        const AreaSpec& e = entries_[i];
        if (e.type != type) {
            continue;
        }
        if (addr < e.start) {
            continue;
        }
        const uint32_t rel = static_cast<uint32_t>(addr) - e.start;
        if (rel + count <= e.count) {
            return &e;
        }
    }
    return nullptr;
}

} // namespace panel