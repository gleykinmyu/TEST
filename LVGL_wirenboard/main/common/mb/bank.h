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

#if __cplusplus >= 202002L
#define PANEL_NO_UNIQUE_ADDRESS [[no_unique_address]]
#else
#define PANEL_NO_UNIQUE_ADDRESS
#endif

namespace panel {

template<size_t N, class H, class I, class D, class C = Coils<>>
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
    if constexpr (sizeof...(Fs) == 0) {
        return false;
    } else {
        return (std::is_same_v<F, Fs> || ...);
    }
}

template<class F, class... Fs>
constexpr uint16_t count_in_pack() {
    uint16_t n = 0;
    if constexpr (sizeof...(Fs) > 0) {
        ((n += std::is_same_v<F, Fs> ? static_cast<uint16_t>(1) : static_cast<uint16_t>(0)), ...);
    }
    return n;
}

template<class T, class... A, class... B, class... C>
constexpr bool type_not_in_other_packs() {
    return !pack_has<T, A...>() && !pack_has<T, B...>() && !pack_has<T, C...>();
}

template<size_t N, class F, class... Fs>
constexpr uint16_t pack_offset() {
    static_assert(pack_has<F, Fs...>(), "field not in pack");
    static_assert(count_in_pack<F, Fs...>() == 1u, "duplicate field in pack");
    size_t off = 0;
    bool found = false;
    ((found = found || std::is_same_v<F, Fs>, off += found ? size_t{0} : field_span<Fs>(N)), ...);
    return static_cast<uint16_t>(off);
}

template<class F, class = void>
struct is_register_field : std::false_type {};

template<class F>
struct is_register_field<F, std::void_t<decltype(F::kWidth)>>
    : std::bool_constant<std::is_base_of_v<RegisterField<F::kWidth>, F> && F::kPerItem> {};

template<class F, class = void>
struct is_block_field : std::false_type {};

template<class F>
struct is_block_field<F, std::void_t<decltype(F::kWidth)>>
    : std::bool_constant<std::is_base_of_v<BlockField<F::kWidth>, F> && !F::kPerItem> {};

template<class F>
constexpr bool is_reg_or_block_field() {
    return is_register_field<F>::value || is_block_field<F>::value;
}

template<class F>
constexpr bool field_width_ok() {
    return F::kWidth >= 1;
}

struct FieldDesc {
    uint16_t offset;
    uint16_t width;
    bool per_item;
};

template<class F>
constexpr FieldDesc make_one_desc(uint16_t off) {
    if constexpr (std::is_base_of_v<BitField, F>) {
        return FieldDesc{off, 1, true};
    } else {
        return FieldDesc{off, static_cast<uint16_t>(F::kWidth), F::kPerItem};
    }
}

template<size_t N, class... Fs>
constexpr std::array<FieldDesc, sizeof...(Fs)> make_field_descs() {
    std::array<FieldDesc, sizeof...(Fs)> arr{};
    if constexpr (sizeof...(Fs) > 0) {
        size_t off = 0;
        size_t idx = 0;
        ((arr[idx++] = make_one_desc<Fs>(static_cast<uint16_t>(off)), off += field_span<Fs>(N)),
         ...);
    }
    return arr;
}

template<class F, class... H, class... I, class... D, class... C>
constexpr bool field_unique_all() {
    return count_in_pack<F, H..., I..., D..., C...>() == 1u;
}

template<class... Fs>
struct pack_fields_unique {
    static constexpr bool value =
        sizeof...(Fs) == 0 || ((count_in_pack<Fs, Fs...>() == 1u) && ...);
};

} // namespace detail

template<size_t N, class... HFs, class... IFs, class... DFs, class... CFs>
class Bank<N, Holding<HFs...>, Input<IFs...>, Discrete<DFs...>, Coils<CFs...>> {
    static_assert(N >= 1, "Bank requires N >= 1");
    static_assert(((detail::is_reg_or_block_field<HFs>() && ...) || sizeof...(HFs) == 0),
                  "Holding allows only RegisterField or BlockField");
    static_assert(((detail::is_reg_or_block_field<IFs>() && ...) || sizeof...(IFs) == 0),
                  "Input allows only RegisterField or BlockField");
    static_assert(((std::is_base_of_v<BitField, DFs> && ...) || sizeof...(DFs) == 0),
                  "Discrete allows only BitField");
    static_assert(((std::is_base_of_v<BitField, CFs> && ...) || sizeof...(CFs) == 0),
                  "Coils allows only BitField");
    static_assert(sizeof...(HFs) == 0 || (true && ... && detail::field_width_ok<HFs>()),
                  "register width must be >= 1");
    static_assert(sizeof...(IFs) == 0 || (true && ... && detail::field_width_ok<IFs>()),
                  "register width must be >= 1");
    static_assert(sizeof...(HFs) == 0 ||
                      (true &&
                       ... && detail::type_not_in_other_packs<HFs, IFs..., DFs..., CFs...>()),
                  "holding field duplicated in another pack");
    static_assert(sizeof...(IFs) == 0 ||
                      (true &&
                       ... && detail::type_not_in_other_packs<IFs, HFs..., DFs..., CFs...>()),
                  "input field duplicated in another pack");
    static_assert(sizeof...(DFs) == 0 ||
                      (true &&
                       ... && detail::type_not_in_other_packs<DFs, HFs..., IFs..., CFs...>()),
                  "discrete field duplicated in another pack");
    static_assert(sizeof...(CFs) == 0 ||
                      (true &&
                       ... && detail::type_not_in_other_packs<CFs, HFs..., IFs..., DFs...>()),
                  "coils field duplicated in another pack");
    static_assert(detail::pack_fields_unique<HFs...>::value, "duplicate field in holding pack");
    static_assert(detail::pack_fields_unique<IFs...>::value, "duplicate field in input pack");
    static_assert(detail::pack_fields_unique<DFs...>::value, "duplicate field in discrete pack");
    static_assert(detail::pack_fields_unique<CFs...>::value, "duplicate field in coils pack");

    static constexpr size_t kHoldingSpan = detail::pack_span<HFs...>(N);
    static constexpr size_t kInputSpan = detail::pack_span<IFs...>(N);
    static constexpr size_t kDiscreteSpan = detail::pack_span<DFs...>(N);
    static constexpr size_t kCoilSpan = detail::pack_span<CFs...>(N);
    static_assert(kHoldingSpan <= 0xFFFF, "holding span overflow");
    static_assert(kInputSpan <= 0xFFFF, "input span overflow");
    static_assert(kDiscreteSpan <= 0xFFFF, "discrete span overflow");
    static_assert(kCoilSpan <= 0xFFFF, "coils span overflow");

public:
    static constexpr uint16_t kNoAddr = 0xFFFF;
    static constexpr uint16_t kHoldingRegs = static_cast<uint16_t>(kHoldingSpan);
    static constexpr uint16_t kInputRegs = static_cast<uint16_t>(kInputSpan);
    static constexpr uint16_t kDiscreteBits = static_cast<uint16_t>(kDiscreteSpan);
    static constexpr uint16_t kCoilBits = static_cast<uint16_t>(kCoilSpan);
    static constexpr size_t kDiscreteStorage =
        kDiscreteBits > 0 ? bit_storage_bytes(kDiscreteBits) : 0;
    static constexpr size_t kCoilStorage = kCoilBits > 0 ? bit_storage_bytes(kCoilBits) : 0;

    Bank() { dirty_.mark_all(); }

    void reset_for_test() {
        holding_.fill(0);
        input_.fill(0);
        discrete_.fill(0);
        coils_.fill(0);
        dirty_.clear();
    }

    template<class F>
    static constexpr bool has() {
        return detail::pack_has<F, HFs...>() || detail::pack_has<F, IFs...>() ||
               detail::pack_has<F, DFs...>() || detail::pack_has<F, CFs...>();
    }

    template<class F>
    static constexpr uint16_t offset() {
        static_assert(has<F>(), "unknown field");
        static_assert(detail::field_unique_all<F, HFs..., IFs..., DFs..., CFs...>(),
                      "duplicate or unknown field");
        if constexpr (detail::pack_has<F, HFs...>()) {
            return detail::pack_offset<N, F, HFs...>();
        } else if constexpr (detail::pack_has<F, IFs...>()) {
            return detail::pack_offset<N, F, IFs...>();
        } else if constexpr (detail::pack_has<F, DFs...>()) {
            return detail::pack_offset<N, F, DFs...>();
        } else {
            return detail::pack_offset<N, F, CFs...>();
        }
    }

    // Access only under RegGuard (see reg_lock.h); does not lock internally.
    template<class F>
    auto get(size_t i) const {
        if constexpr (detail::pack_has<F, HFs...>()) {
            return read_regs<F>(holding_, i);
        } else if constexpr (detail::pack_has<F, IFs...>()) {
            return read_regs<F>(input_, i);
        } else if constexpr (detail::pack_has<F, DFs...>()) {
            PANEL_BANK_BOUNDS(i, N);
            return get_bit(discrete_.data(), offset<F>() + i);
        } else {
            PANEL_BANK_BOUNDS(i, N);
            return get_bit(coils_.data(), offset<F>() + i);
        }
    }

    template<class F, class V>
    void set(size_t i, V&& v) {
        if constexpr (detail::pack_has<F, HFs...>()) {
            write_regs<F>(holding_, i, v);
        } else if constexpr (detail::pack_has<F, IFs...>()) {
            write_regs<F>(input_, i, v);
        } else if constexpr (detail::pack_has<F, DFs...>()) {
            PANEL_BANK_BOUNDS(i, N);
            set_bit(discrete_.data(), offset<F>() + i, static_cast<bool>(v));
        } else {
            PANEL_BANK_BOUNDS(i, N);
            set_bit(coils_.data(), offset<F>() + i, static_cast<bool>(v));
        }
    }

    // Under RegGuard; after unlock notify UI (e.g. Modbus::notify_ui()).
    template<class F, class V>
    void set_and_mark(size_t i, V&& v) {
        set<F>(i, std::forward<V>(v));
        mark_dirty_for<F>(i);
    }

    DirtyMask<N>& dirty() { return dirty_; }
    const DirtyMask<N>& dirty() const { return dirty_; }

    template<class Registrar>
    bool register_mb(Registrar& registrar, uint16_t holding_start,
                     uint16_t input_start = kNoAddr, uint16_t discrete_start = kNoAddr,
                     uint16_t coils_start = kNoAddr) {
        AreaSpec specs[4]{};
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
        if constexpr (kCoilBits > 0) {
            if (coils_start == kNoAddr) {
                return false;
            }
            specs[n++] = AreaSpec{AreaType::Coils, coils_start, kCoilBits, coils_.data(),
                                  &Bank::coils_sink_thunk, this};
        } else if (coils_start != kNoAddr) {
            return false;
        }
        if (n == 0) {
            return false;
        }
        return registrar.add_areas(specs, n);
    }

private:
    static constexpr auto kHoldingDescs = detail::make_field_descs<N, HFs...>();
    static constexpr auto kCoilDescs = detail::make_field_descs<N, CFs...>();

    static void holding_sink_thunk(void* ctx, uint16_t rel, uint16_t qty) {
        static_cast<Bank*>(ctx)->on_field_written(kHoldingDescs, rel, qty);
    }

    static void coils_sink_thunk(void* ctx, uint16_t rel, uint16_t qty) {
        static_cast<Bank*>(ctx)->on_field_written(kCoilDescs, rel, qty);
    }

    template<class F>
    void mark_dirty_for(size_t i) {
        static_assert(has<F>(), "unknown field");
        if constexpr (detail::is_block_field<F>::value) {
            dirty_.mark_all();
        } else {
            PANEL_BANK_BOUNDS(i, N);
            dirty_.mark(i);
        }
    }

    template<size_t DCount>
    void on_field_written(const std::array<detail::FieldDesc, DCount>& descs, uint16_t rel,
                          uint16_t qty) {
        const uint32_t wr_b = rel;
        const uint32_t wr_e = static_cast<uint32_t>(rel) + qty;
        for (const detail::FieldDesc& d : descs) {
            const uint32_t f_b = d.offset;
            const uint32_t f_e =
                f_b + (d.per_item ? static_cast<uint32_t>(N) * d.width : d.width);
            if (wr_e <= f_b || wr_b >= f_e) {
                continue;
            }
            if (!d.per_item) {
                dirty_.mark_all();
                return;
            }
            const uint32_t hit_b = wr_b > f_b ? wr_b : f_b;
            const uint32_t hit_e = wr_e < f_e ? wr_e : f_e;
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

    PANEL_NO_UNIQUE_ADDRESS std::array<uint16_t, kHoldingSpan> holding_{};
    PANEL_NO_UNIQUE_ADDRESS std::array<uint16_t, kInputSpan> input_{};
    PANEL_NO_UNIQUE_ADDRESS std::array<uint8_t, kDiscreteStorage> discrete_{};
    PANEL_NO_UNIQUE_ADDRESS std::array<uint8_t, kCoilStorage> coils_{};
    DirtyMask<N> dirty_{};
};

} // namespace panel

#undef PANEL_NO_UNIQUE_ADDRESS
#undef PANEL_BANK_BOUNDS