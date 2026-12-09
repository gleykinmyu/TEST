#pragma once

#include <cstddef>

namespace panel {

template<size_t W>
struct RegisterField {
    static constexpr size_t kWidth = W;
    static constexpr bool kPerItem = true;
};

template<size_t K>
struct BlockField {
    static constexpr size_t kWidth = K;
    static constexpr bool kPerItem = false;
};

struct BitField {};

template<class... F>
struct Holding {};

template<class... F>
struct Input {};

template<class... F>
struct Discrete {};

template<class... F>
struct Coils {};

} // namespace panel