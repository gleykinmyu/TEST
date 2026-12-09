#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace panel {

template<size_t N>
class DirtyMask {
    static_assert(N >= 1, "DirtyMask requires N >= 1");

public:
    static constexpr size_t kWords = (N + 31) / 32;

    void mark(size_t i) { mark_range(i, 1); }

    void mark_range(size_t first, size_t count) {
        if (count == 0 || first >= N) {
            return;
        }
        const size_t end = first + count;
        const size_t clipped_end = end > N ? N : end;
        if (first >= clipped_end) {
            return;
        }
        size_t i = first;
        while (i < clipped_end) {
            const size_t w = i / 32;
            const size_t bit_in_word = i % 32;
            const size_t room = 32 - bit_in_word;
            const size_t run = clipped_end - i;
            const size_t nbits = run < room ? run : room;
            uint32_t mask = ((nbits >= 32) ? ~0u : ((1u << nbits) - 1u)) << bit_in_word;
            words_[w].fetch_or(mask, std::memory_order_release);
            i += nbits;
        }
    }

    void mark_all() { mark_range(0, N); }

    void clear() {
        for (size_t w = 0; w < kWords; ++w) {
            words_[w].store(0, std::memory_order_release);
        }
    }

    bool any() const {
        for (size_t w = 0; w < kWords; ++w) {
            if (words_[w].load(std::memory_order_acquire) != 0) {
                return true;
            }
        }
        return false;
    }

    template<class Fn>
    void take(Fn&& fn) {
        for (size_t w = 0; w < kWords; ++w) {
            const uint32_t bits = words_[w].exchange(0, std::memory_order_acq_rel);
            if (bits == 0) {
                continue;
            }
            const size_t base = w * 32;
            uint32_t work = bits;
            while (work != 0) {
                const unsigned b = trailing_zero(work);
                work &= work - 1u;
                const size_t idx = base + b;
                if (idx < N) {
                    fn(idx);
                }
            }
        }
    }

private:
    static unsigned trailing_zero(uint32_t v) {
#if defined(__GNUC__) || defined(__clang__)
        return static_cast<unsigned>(__builtin_ctz(v));
#else
        unsigned n = 0;
        while ((v & 1u) == 0u) {
            v >>= 1;
            ++n;
        }
        return n;
#endif
    }

    std::array<std::atomic<uint32_t>, kWords> words_{};
};

} // namespace panel