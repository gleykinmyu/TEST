#include "mb/esp_mb_glue.h"

#include <atomic>

namespace {

std::atomic<bool> g_broadcast{false};
std::atomic<unsigned> g_ok{0};
std::atomic<unsigned> g_err{0};

} // namespace

namespace panel {

bool esp_mb_begin_request() {
    return !g_broadcast.load(std::memory_order_relaxed);
}

void esp_mb_note_result(const bool ok) {
    if (ok) {
        g_ok.fetch_add(1, std::memory_order_relaxed);
    } else {
        g_err.fetch_add(1, std::memory_order_relaxed);
    }
}

} // namespace panel

void esp_stub_set_broadcast(const bool broadcast) {
    g_broadcast.store(broadcast, std::memory_order_relaxed);
}

void esp_stub_reset_counters() {
    g_ok.store(0, std::memory_order_relaxed);
    g_err.store(0, std::memory_order_relaxed);
}

unsigned esp_stub_ok_count() {
    return g_ok.load(std::memory_order_relaxed);
}

unsigned esp_stub_err_count() {
    return g_err.load(std::memory_order_relaxed);
}