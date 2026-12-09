#pragma once

#include "mb/bits.h"
#include "mb/dirty.h"
#include "mb/field.h"
#include "mb/mb_areas.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <type_traits>

#if defined(ESP_PLATFORM) && !defined(PANEL_REG_LOCK_TEST)
#define PANEL_BANK_BOUNDS(i, limit)                                                                \
    do {                                                                                           \
        if ((i) >= (limit)) {                                                                      \
            abort();                                                                               \
        }                                                                                          \
    } while (0)
#else
#include <cassert>
#define PANEL_BANK_BOUNDS(i, limit) assert((i) < (limit))
#endif

namespace panel {

template<size_t N, class H, class I, class D>
class Bank;

namespace detail {

template<class F>
constexpr size_t field_span(size_t n) {
    if constexpr (std::is_base_of_v<BitField, F>) {
        return n;
    } else {
        return F::kPerItem ? n * F::kWidth : F::kWidth;
    }
}

template<class... Fs>
constexpr size_t pack_span(size_t n) {
    if constexpr (sizeof...(Fs) == 0) {
        return 0;
    } else {
        return (field_span<Fs>(n) + ... + size_t{0});
    }
}

template<class F, class... Fs>
constexpr bool pack_has() {
    return (std::is_same_v<F, Fs> || ...);
}

template<size_t N, class F, class... Fs>
constexpr uint16_t pack_offset() {
    static_assert(pack_has<F, Fs...>(), "field not in pack");
    static_assert(((std::is_same_v<F, Fs> ? 1u : 0u) + ...) == 1u, "duplicate field");
    size_t off = 0;
    bool found = false;
    ((found = found || std::is_same_v<F, Fs>, off += found ? size_t{0} : field_span<Fs>(N)), ...);
    return static_cast<uint16_t>(off);
}

struct HoldingFieldDesc {
    uint16_t offset;
    uint16_t width;
    bool per_item;
};

template<size_t N, class... HFs>
constexpr std::array<HoldingFieldDesc, sizeof...(HFs)> make_holding_descs() {
    std::array<HoldingFieldDesc, sizeof...(HFs)> arr{};
    if constexpr (sizeof...(HFs) > 0) {
        size_t off = 0;
        size_t idx = 0;
        ((arr[idx++] = HoldingFieldDesc{static_cast<uint16_t>(off),
                                        static_cast<uint16_t>(HFs::kWidth), HFs::kPerItem},
          off += field_span<HFs>(N)),
         ...);
    }
    return arr;
}

} // namespace detail

template<size_t N, class... HFs, class... IFs, class... DFs>
class Bank<N, Holding<HFs...>, Input<IFs...>, Discrete<DFs...>> {
    static_assert(N >= 1, "Bank requires N >= 1");
    static_assert((std::is_base_of_v<BitField, DFs> && ...), "Discrete allows only BitField");
    static_assert((!std::is_base_of_v<BitField, HFs> && ...), "Holding cannot contain BitField");
    static_assert((!std::is_base_of_v<BitField, IFs> && ...), "Input cannot contain BitField");

    static constexpr size_t kHoldingSpan = detail::pack_span<HFs...>(N);
    static constexpr size_t kInputSpan = detail::pack_span<IFs...>(N);
    static constexpr size_t kDiscreteSpan = detail::pack_span<DFs...>(N);
    static_assert(kHoldingSpan <= 0xFFFF, "holding span overflow");
    static_assert(kInputSpan <= 0xFFFF, "input span overflow");
    static_assert(kDiscreteSpan <= 0xFFFF, "discrete span overflow");

public:
    static constexpr uint16_t kNoAddr = 0xFFFF;
    static constexpr uint16_t kHoldingRegs = static_cast<uint16_t>(kHoldingSpan);
    static constexpr uint16_t kInputRegs = static_cast<uint16_t>(kInputSpan);
    static constexpr uint16_t kDiscreteBits = static_cast<uint16_t>(kDiscreteSpan);
    static constexpr size_t kDiscreteStorage =
        kDiscreteBits > 0 ? discrete_storage_bytes(kDiscreteBits) : 0;

    Bank() { dirty_.mark_all(); }

    void reset_for_test() {
        holding_.fill(0);
        input_.fill(0);
        discrete_.fill(0);
        dirty_.clear();
    }

    template<class F>
    static constexpr bool has() {
        return detail::pack_has<F, HFs...>() || detail::pack_has<F, IFs...>() ||
               detail::pack_has<F, DFs...>();
    }

    template<class F>
    static constexpr uint16_t offset() {
        static_assert(has<F>(), "unknown field");
        if constexpr (detail::pack_has<F, HFs...>()) {
            return detail::pack_offset<N, F, HFs...>();
        } else if constexpr (detail::pack_has<F, IFs...>()) {
            return detail::pack_offset<N, F, IFs...>();
        } else {
            return detail::pack_offset<N, F, DFs...>();
        }
    }

    // Access only under RegGuard (see reg_lock.h); does not lock internally.
    template<class F>
    auto get(size_t i) const {
        if constexpr (detail::pack_has<F, HFs...>()) {
            return read_regs<F>(holding_, i);
        } else if constexpr (detail::pack_has<F, IFs...>()) {
            return read_regs<F>(input_, i);
        } else {
            PANEL_BANK_BOUNDS(i, N);
            return get_bit(discrete_.data(), offset<F>() + i);
        }
    }

    template<class F, class V>
    void set(size_t i, V&& v) {
        if constexpr (detail::pack_has<F, HFs...>()) {
            write_regs<F>(holding_, i, v);
        } else if constexpr (detail::pack_has<F, IFs...>()) {
            write_regs<F>(input_, i, v);
        } else {
            PANEL_BANK_BOUNDS(i, N);
            set_bit(discrete_.data(), offset<F>() + i, static_cast<bool>(v));
        }
    }

    DirtyMask<N>& dirty() { return dirty_; }
    const DirtyMask<N>& dirty() const { return dirty_; }

    template<class Registrar>
    bool register_mb(Registrar& registrar, uint16_t holding_start,
                     uint16_t input_start = kNoAddr, uint16_t discrete_start = kNoAddr) {
        AreaSpec specs[3]{};
        size_t n = 0;
        if constexpr (kHoldingRegs > 0) {
            if (holding_start == kNoAddr) {
                return false;
            }
            specs[n++] = AreaSpec{AreaType::Holding, holding_start, kHoldingRegs, holding_.data(),
                                  &Bank::holding_sink_thunk, this};
        } else if (holding_start != kNoAddr) {
            return false;
        }
        if constexpr (kInputRegs > 0) {
            if (input_start == kNoAddr) {
                return false;
            }
            specs[n++] = AreaSpec{AreaType::Input, input_start, kInputRegs, input_.data(), nullptr,
                                  nullptr};
        } else if (input_start != kNoAddr) {
            return false;
        }
        if constexpr (kDiscreteBits > 0) {
            if (discrete_start == kNoAddr) {
                return false;
            }
            specs[n++] = AreaSpec{AreaType::Discrete, discrete_start, kDiscreteBits,
                                  discrete_.data(), nullptr, nullptr};
        } else if (discrete_start != kNoAddr) {
            return false;
        }
        if (n == 0) {
            return false;
        }
        return registrar.add_areas(specs, n);
    }

private:
    static constexpr auto kHoldingDescs = detail::make_holding_descs<N, HFs...>();

    static void holding_sink_thunk(void* ctx, uint16_t rel, uint16_t qty) {
        static_cast<Bank*>(ctx)->on_holding_written(rel, qty);
    }

    void on_holding_written(uint16_t rel, uint16_t qty) {
        const uint32_t wr_b = rel;
        const uint32_t wr_e = static_cast<uint32_t>(rel) + qty;
        for (const detail::HoldingFieldDesc& d : kHoldingDescs) {
            if (!d.per_item) {
                continue;
            }
            const uint32_t f_b = d.offset;
            const uint32_t f_e = f_b + static_cast<uint32_t>(N) * d.width;
            const uint32_t hit_b = wr_b > f_b ? wr_b : f_b;
            const uint32_t hit_e = wr_e < f_e ? wr_e : f_e;
            if (hit_b >= hit_e) {
                continue;
            }
            const size_t e0 = (hit_b - f_b) / d.width;
            const size_t e1 = (hit_e - 1 - f_b) / d.width + 1;
            dirty_.mark_range(e0, e1 - e0);
        }
    }

    template<class F, size_t S>
    static auto read_regs(const std::array<uint16_t, S>& area, size_t i) {
        const size_t base = offset<F>();
        if constexpr (F::kPerItem && F::kWidth > 1) {
            PANEL_BANK_BOUNDS(i, N);
            std::array<uint16_t, F::kWidth> out{};
            for (size_t w = 0; w < F::kWidth; ++w) {
                out[w] = area[base + i * F::kWidth + w];
            }
            return out;
        } else {
            PANEL_BANK_BOUNDS(i, F::kPerItem ? N : F::kWidth);
            return area[base + i];
        }
    }

    template<class F, size_t S, class V>
    static void write_regs(std::array<uint16_t, S>& area, size_t i, const V& v) {
        const size_t base = offset<F>();
        if constexpr (F::kPerItem && F::kWidth > 1) {
            PANEL_BANK_BOUNDS(i, N);
            for (size_t w = 0; w < F::kWidth; ++w) {
                area[base + i * F::kWidth + w] = v[w];
            }
        } else {
            PANEL_BANK_BOUNDS(i, F::kPerItem ? N : F::kWidth);
            area[base + i] = v;
        }
    }

    std::array<uint16_t, kHoldingSpan> holding_{};
    std::array<uint16_t, kInputSpan> input_{};
    std::array<uint8_t, kDiscreteStorage> discrete_{};
    DirtyMask<N> dirty_{};
};

} // namespace panel