#include "latency_diag.hpp"

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG

#include "esp_log.h"
#include "esp_timer.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cstring>

namespace latency_diag {
namespace {

static const char* TAG = "latency";

constexpr size_t kReservoir = 256;
constexpr int64_t kLogIntervalUs = 5 * 1000 * 1000;

struct StatBucket {
    uint64_t count = 0;
    int64_t sum_us = 0;
    int64_t min_us = INT64_MAX;
    int64_t max_us = 0;
    std::array<int64_t, kReservoir> reservoir{};
    size_t reservoir_fill = 0;
    size_t reservoir_seen = 0;
};

struct Counters {
    uint64_t uart_read_zero_waits_50ms = 0;
    uint64_t uart_hw_fifo_ovf = 0;
    uint64_t buffer_full = 0;
    uint64_t frame_err = 0;
    uint64_t parity_err = 0;
    uint64_t fast_dedup_skip = 0;
    uint64_t lvgl_lock_fail = 0;
    size_t fast_queue_depth_max = 0;
    uint64_t fast_retries = 0;
};

StatBucket g_stats[static_cast<size_t>(Metric::Count)];
Counters g_cnt;
int64_t s_last_log_us = 0;
int64_t s_touch_begin_us = 0;

void reservoir_add(StatBucket& b, int64_t v) {
    b.reservoir_seen++;
    if (b.reservoir_fill < kReservoir) {
        b.reservoir[b.reservoir_fill++] = v;
        return;
    }
    const size_t j = static_cast<size_t>(b.reservoir_seen % kReservoir);
    b.reservoir[j] = v;
}

void record(Metric m, int64_t delta_us) {
    if (delta_us < 0) {
        delta_us = 0;
    }
    auto& b = g_stats[static_cast<size_t>(m)];
    b.count++;
    b.sum_us += static_cast<uint64_t>(delta_us);
    if (delta_us < b.min_us) {
        b.min_us = delta_us;
    }
    if (delta_us > b.max_us) {
        b.max_us = delta_us;
    }
    reservoir_add(b, delta_us);
}

void percentile_copy(const StatBucket& b, int64_t* out, size_t& n) {
    n = b.reservoir_fill;
    if (n == 0) {
        return;
    }
    std::memcpy(out, b.reservoir.data(), n * sizeof(int64_t));
    std::sort(out, out + n);
}

int64_t pct(const int64_t* sorted, size_t n, int p) {
    if (n == 0) {
        return 0;
    }
    const size_t idx = (n * static_cast<size_t>(p) + 99) / 100;
    const size_t clamped = idx >= n ? n - 1 : (idx > 0 ? idx - 1 : 0);
    return sorted[clamped];
}

const char* metric_name(Metric m) {
    switch (m) {
    case Metric::UartRead:
        return "uart_read";
    case Metric::FrameToComplete:
        return "frame_to_complete";
    case Metric::Fc02:
        return "fc02";
    case Metric::Fc04:
        return "fc04";
    case Metric::Fc06:
        return "fc06";
    case Metric::Fc16:
        return "fc16";
    case Metric::Fast46Poll:
        return "fast46_poll";
    case Metric::Fast46Config:
        return "fast46_config";
    case Metric::TxWrite:
        return "tx_write";
    case Metric::FastNotify:
        return "fast_notify";
    case Metric::LvglLockWait:
        return "lvgl_lock_wait";
    case Metric::LvglLockHeld:
        return "lvgl_lock_held";
    case Metric::UiSyncTotal:
        return "ui_sync_total";
    case Metric::TouchToFastNotify:
        return "touch_to_fast_notify";
    case Metric::FastQueueDwell:
        return "fast_queue_dwell";
    default:
        return "?";
    }
}

void log_metric_line(Metric m) {
    const auto& b = g_stats[static_cast<size_t>(m)];
    if (b.count == 0) {
        return;
    }
    int64_t sorted[kReservoir];
    size_t n = 0;
    percentile_copy(b, sorted, n);
    const int64_t avg = static_cast<int64_t>(b.sum_us / b.count);
    const int64_t p50 = pct(sorted, n, 50);
    const int64_t p95 = pct(sorted, n, 95);
    const int64_t p99 = pct(sorted, n, 99);
  ESP_LOGI(TAG, "%s n=%llu avg=%lld min=%lld p50=%lld p95=%lld p99=%lld max=%lld",
             metric_name(m), static_cast<unsigned long long>(b.count),
             static_cast<long long>(avg), static_cast<long long>(b.min_us),
             static_cast<long long>(p50), static_cast<long long>(p95),
             static_cast<long long>(p99), static_cast<long long>(b.max_us));
}

} // namespace

void record_us(const Metric m, const int64_t delta_us) {
    record(m, delta_us);
}

void touch_notify_begin() {
    s_touch_begin_us = esp_timer_get_time();
}

void touch_notify_end() {
    if (s_touch_begin_us == 0) {
        return;
    }
    record(Metric::TouchToFastNotify, esp_timer_get_time() - s_touch_begin_us);
    s_touch_begin_us = 0;
}

void note_fast_queue_depth(const size_t depth) {
    if (depth > g_cnt.fast_queue_depth_max) {
        g_cnt.fast_queue_depth_max = depth;
    }
}

void note_fast_retries(const uint8_t retries) {
    if (retries > 0) {
        g_cnt.fast_retries += retries;
    }
}

void inc_uart_read_zero_waits_50ms() {
    g_cnt.uart_read_zero_waits_50ms++;
}

void inc_uart_hw_fifo_ovf() {
    g_cnt.uart_hw_fifo_ovf++;
}

void inc_uart_buffer_full() {
    g_cnt.buffer_full++;
}

void inc_uart_frame_err() {
    g_cnt.frame_err++;
}

void inc_uart_parity_err() {
    g_cnt.parity_err++;
}

void inc_fast_dedup_skip() {
    g_cnt.fast_dedup_skip++;
}

void inc_lvgl_lock_fail() {
    g_cnt.lvgl_lock_fail++;
}

void log_summary_if_due() {
    const int64_t now = esp_timer_get_time();
    if (now - s_last_log_us < kLogIntervalUs) {
        return;
    }
    s_last_log_us = now;

    for (size_t i = 0; i < static_cast<size_t>(Metric::Count); ++i) {
        log_metric_line(static_cast<Metric>(i));
    }

    ESP_LOGI(TAG,
             "cnt uart_zero50=%llu fifo_ovf=%llu buf_full=%llu frame_err=%llu parity=%llu "
             "dedup=%llu lvgl_lock_fail=%llu fast_q_max=%zu fast_retries=%llu",
             static_cast<unsigned long long>(g_cnt.uart_read_zero_waits_50ms),
             static_cast<unsigned long long>(g_cnt.uart_hw_fifo_ovf),
             static_cast<unsigned long long>(g_cnt.buffer_full),
             static_cast<unsigned long long>(g_cnt.frame_err),
             static_cast<unsigned long long>(g_cnt.parity_err),
             static_cast<unsigned long long>(g_cnt.fast_dedup_skip),
             static_cast<unsigned long long>(g_cnt.lvgl_lock_fail), g_cnt.fast_queue_depth_max,
             static_cast<unsigned long long>(g_cnt.fast_retries));
}

} // namespace latency_diag

#else

namespace latency_diag {
void inc_fast_dedup_skip() {}
} // namespace latency_diag

#endif

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
namespace panel {
void fast_modbus_diag_note_dedup_skip() {
    latency_diag::inc_fast_dedup_skip();
}

void fast_modbus_diag_record_queue_dwell(const int64_t dwell_us) {
    latency_diag::record_us(latency_diag::Metric::FastQueueDwell, dwell_us);
}
} // namespace panel
#endif