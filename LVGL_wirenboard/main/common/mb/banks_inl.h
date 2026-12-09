#pragma once

#include <cstddef>
#include <cstring>

namespace panel {

template <size_t N>
ButtonView ButtonBank<N>::view() {
    return ButtonView{N, holding.enabled, holding.color, holding.label,
                      click_count, pressed, &dirty};
}

template <size_t N>
bool ButtonBank<N>::add_to(RegisterMap& map, uint16_t holding_start, uint16_t input_start,
                           uint16_t discrete_start, bool multi_numeric) {
    view_cache_ = view();
    holding_segs_[0] = HoldingSegment{0,
                                     static_cast<uint16_t>(N),
                                     SegKind::Flag,
                                     &dirty.enabled,
                                     button_enabled_written,
                                     &view_cache_};
    holding_segs_[1] = HoldingSegment{static_cast<uint16_t>(N),
                                     static_cast<uint16_t>(N),
                                     SegKind::ColorIndex,
                                     &dirty.color,
                                     nullptr,
                                     nullptr};
    holding_segs_[2] = HoldingSegment{static_cast<uint16_t>(N * 2),
                                     static_cast<uint16_t>(N),
                                     SegKind::Text,
                                     &dirty.label,
                                     nullptr,
                                     nullptr};

    const uint16_t hold_count = static_cast<uint16_t>(N * 2 + N * kTextRegCount);
    holding_region_ = HoldingRegion{holding_start,
                                    hold_count,
                                    reinterpret_cast<uint16_t*>(&holding),
                                    holding_segs_.data(),
                                    holding_segs_.size(),
                                    multi_numeric};
    if (!map.add_holding(holding_region_)) {
        return false;
    }

    InputRegion input{input_start, static_cast<uint16_t>(N), click_count};
    if (!map.add_input(input)) {
        return false;
    }

    DiscreteRegion disc{discrete_start,
                        static_cast<uint16_t>(N),
                        pressed,
                        discrete_storage_bytes(N)};
    return map.add_discrete(disc);
}

template <size_t N>
LabelView LabelBank<N>::view() {
    return LabelView{N, holding.color, holding.text, &dirty};
}

template <size_t N>
bool LabelBank<N>::add_to(RegisterMap& map, uint16_t holding_start, bool multi_numeric) {
    holding_segs_[0] = HoldingSegment{0,
                                     static_cast<uint16_t>(N),
                                     SegKind::ColorIndex,
                                     &dirty.color,
                                     nullptr,
                                     nullptr};
    holding_segs_[1] = HoldingSegment{static_cast<uint16_t>(N),
                                     static_cast<uint16_t>(N),
                                     SegKind::Text,
                                     &dirty.text,
                                     nullptr,
                                     nullptr};

    const uint16_t hold_count = static_cast<uint16_t>(N + N * kTextRegCount);
    holding_region_ = HoldingRegion{holding_start,
                                    hold_count,
                                    reinterpret_cast<uint16_t*>(&holding),
                                    holding_segs_.data(),
                                    holding_segs_.size(),
                                    multi_numeric};
    return map.add_holding(holding_region_);
}

template <size_t N>
LedView LedBank<N>::view() {
    return LedView{N, holding.color, holding.state, &dirty};
}

template <size_t N>
bool LedBank<N>::add_to(RegisterMap& map, uint16_t holding_start, bool multi_numeric) {
    holding_segs_[0] = HoldingSegment{0,
                                     static_cast<uint16_t>(N),
                                     SegKind::ColorIndex,
                                     &dirty.color,
                                     nullptr,
                                     nullptr};
    holding_segs_[1] = HoldingSegment{static_cast<uint16_t>(N),
                                     static_cast<uint16_t>(N),
                                     SegKind::Flag,
                                     &dirty.state,
                                     nullptr,
                                     nullptr};

    const uint16_t hold_count = static_cast<uint16_t>(N * 2);
    holding_region_ = HoldingRegion{holding_start,
                                    hold_count,
                                    reinterpret_cast<uint16_t*>(&holding),
                                    holding_segs_.data(),
                                    holding_segs_.size(),
                                    multi_numeric};
    return map.add_holding(holding_region_);
}

} // namespace panel