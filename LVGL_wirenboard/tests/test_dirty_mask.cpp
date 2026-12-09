#include "mb/dirty.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <random>
#include <thread>
#include <vector>

namespace {

template<size_t N>
void test_dirty_basic() {
    panel::DirtyMask<N> d;
    assert(!d.any());
    d.mark(0);
    assert(d.any());
    int hits = 0;
    d.take([&](size_t i) {
        assert(i == 0);
        ++hits;
    });
    assert(hits == 1);
    assert(!d.any());
}

template<size_t N>
void test_dirty_mark_range() {
    panel::DirtyMask<N> d;
    d.mark_range(0, N);
    assert(d.any());
    size_t count = 0;
    d.take([&](size_t) { ++count; });
    assert(count == N);
}

int test_dirty_multithreaded() {
    constexpr size_t N = 100;
    panel::DirtyMask<N> d;
    std::atomic<bool> stop{false};
    std::vector<std::thread> writers;
    for (int t = 0; t < 4; ++t) {
        writers.emplace_back([&, t]() {
            std::mt19937 rng(static_cast<uint32_t>(t + 1));
            std::uniform_int_distribution<size_t> dist(0, N - 1);
            while (!stop.load(std::memory_order_relaxed)) {
                d.mark(dist(rng));
            }
            d.mark_all();
        });
    }

    std::vector<bool> seen(N, false);
    for (int round = 0; round < 100; ++round) {
        d.take([&](size_t i) { seen[i] = true; });
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    stop.store(true, std::memory_order_relaxed);
    for (auto& th : writers) {
        th.join();
    }
    d.mark_all();
    d.take([&](size_t i) { seen[i] = true; });

    for (size_t i = 0; i < N; ++i) {
        assert(seen[i]);
    }
    return 0;
}

int test_dirty_take_reentrant_mark() {
    panel::DirtyMask<8> d;
    d.mark(1);
    std::vector<size_t> first;
    d.take([&](size_t i) {
        first.push_back(i);
        if (i == 1) {
            d.mark(7);
        }
    });
    assert(first.size() == 1 && first[0] == 1);
    std::vector<size_t> second;
    d.take([&](size_t i) { second.push_back(i); });
    assert(second.size() == 1 && second[0] == 7);
    return 0;
}

} // namespace

int run_dirty_mask_tests() {
    test_dirty_basic<1>();
    test_dirty_basic<32>();
    test_dirty_basic<33>();
    test_dirty_basic<64>();
    test_dirty_mark_range<32>();
    test_dirty_mark_range<33>();
    test_dirty_mark_range<100>();
    assert(test_dirty_take_reentrant_mark() == 0);
    assert(test_dirty_multithreaded() == 0);
    return 0;
}