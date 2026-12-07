#pragma once

#include <cstddef>
#include <cstdint>

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG

namespace latency_diag {

enum class Metric : uint8_t {
    UartRead = 0,
    FrameToComplete,
    Fc02,
    Fc04,
    Fc06,
    Fc16,
    Fast46Poll,
    Fast46Config,
    TxWrite,
    FastNotify,
    LvglLockWait,
    LvglLockHeld,
    UiSyncTotal,
    TouchToFastNotify,
    FastQueueDwell,
    Count
};

void record_us(Metric m, int64_t delta_us);
void touch_notify_begin();
void touch_notify_end();
void note_fast_queue_depth(size_t depth);
void note_fast_retries(uint8_t retries);
void inc_uart_read_zero_waits_50ms();
void inc_uart_hw_fifo_ovf();
void inc_uart_buffer_full();
void inc_uart_frame_err();
void inc_uart_parity_err();
void inc_fast_dedup_skip();
void inc_lvgl_lock_fail();
void log_summary_if_due();

} // namespace latency_diag

#else

namespace latency_diag {

enum class Metric : uint8_t {};

inline void record_us(Metric, int64_t) {}
inline void touch_notify_begin() {}
inline void touch_notify_end() {}
inline void note_fast_queue_depth(size_t) {}
inline void note_fast_retries(uint8_t) {}
inline void inc_uart_read_zero_waits_50ms() {}
inline void inc_uart_hw_fifo_ovf() {}
inline void inc_uart_buffer_full() {}
inline void inc_uart_frame_err() {}
inline void inc_uart_parity_err() {}
inline void inc_fast_dedup_skip() {}
inline void inc_lvgl_lock_fail() {}
inline void log_summary_if_due() {}

} // namespace latency_diag

#endif