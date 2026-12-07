#include "rs485_diag.hpp"

#include "app_config.h"

#if !APP_RS485_DIAG_ENABLED
namespace rs485_diag {} // namespace rs485_diag
#endif

#if APP_RS485_DIAG_ENABLED

#include "board_driver.hpp"
#include "status_line.hpp"

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <array>
#include <atomic>
#include <cstdio>
#include <mutex>

namespace rs485_diag {
namespace {

constexpr size_t kRingSize = 32;
constexpr size_t kNoteSize = 16;

constexpr uint16_t kFlagCrcOk = 1u << 0;
constexpr uint16_t kFlagException = 1u << 1;
constexpr uint16_t kFlagTxAttempted = 1u << 2;
constexpr uint16_t kFlagTxOk = 1u << 3;

struct Record {
    uint32_t tick_ms = 0;
    uint8_t slave = 0;
    uint8_t func = 0;
    uint16_t start_reg = 0;
    uint16_t quantity = 0;
    uint16_t frame_len = 0;
    uint16_t flags = 0;
    DiscardReason discard = DiscardReason::None;
    uint8_t extra = 0;
    uint32_t rx_to_tx_us = 0;
};

enum class NoteType : uint8_t {
    Fc16Label = 1,
    Fc02Read,
    Fc06Enabled,
    LvglLabel,
};

struct DiagNote {
    NoteType type = NoteType::Fc16Label;
    uint32_t tick_ms = 0;
    size_t btn = 0;
    uint16_t start = 0;
    uint16_t qty = 0;
    uint8_t byte_count = 0;
    uint8_t payload8[8]{};
    size_t payload_len = 0;
    int utf8_result = 0;
    bool model_applied = false;
    uint8_t tail_cleared_from = 0;
    uint8_t mask6 = 0;
    uint8_t resp_first_byte = 0;
    uint16_t fc06_value = 0;
    bool pressed_was = false;
    bool pressed_now = false;
};

std::array<Record, kRingSize> g_ring{};
std::atomic<uint32_t> g_ring_write{0};
std::atomic<uint32_t> g_ring_read{0};

std::array<DiagNote, kNoteSize> g_notes{};
std::atomic<uint32_t> g_note_write{0};
std::atomic<uint32_t> g_note_read{0};
std::mutex g_note_mu;

std::atomic<uint64_t> g_crc_fail_total{0};
std::atomic<uint64_t> g_uart_fifo_ovf{0};
std::atomic<uint64_t> g_uart_buffer_full{0};
std::atomic<uint64_t> g_uart_frame_err{0};
std::atomic<uint64_t> g_uart_parity_err{0};
std::atomic<uint64_t> g_acc_overflow_total{0};
std::atomic<uint64_t> g_lvgl_lock_timeout{0};
std::atomic<uint64_t> g_gt911_read_err{0};

uint32_t tick_ms_now() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

void ring_push(Record rec) {
    const uint32_t w = g_ring_write.load(std::memory_order_relaxed);
    g_ring[w % kRingSize] = rec;
    g_ring_write.store(w + 1, std::memory_order_release);
}

void note_push(DiagNote n) {
    n.tick_ms = tick_ms_now();
    std::lock_guard<std::mutex> lock(g_note_mu);
    const uint32_t w = g_note_write.load(std::memory_order_relaxed);
    g_notes[w % kNoteSize] = n;
    g_note_write.store(w + 1, std::memory_order_release);
}

void hook_fc16_label(size_t btn, uint16_t start, uint16_t qty, uint8_t byte_count,
                     const uint8_t* payload, size_t payload_len, int utf8_result, bool model_applied,
                     uint8_t tail_cleared_from) {
    DiagNote n{};
    n.type = NoteType::Fc16Label;
    n.btn = btn;
    n.start = start;
    n.qty = qty;
    n.byte_count = byte_count;
    n.payload_len = payload_len < 8 ? payload_len : 8;
    for (size_t i = 0; i < n.payload_len; ++i) {
        n.payload8[i] = payload[i];
    }
    n.utf8_result = utf8_result;
    n.model_applied = model_applied;
    n.tail_cleared_from = tail_cleared_from;
    note_push(n);
}

void hook_fc02_read(uint16_t start, uint16_t qty, uint8_t pressed_enabled_mask6,
                    uint8_t resp_first_byte) {
    DiagNote n{};
    n.type = NoteType::Fc02Read;
    n.start = start;
    n.qty = qty;
    n.mask6 = pressed_enabled_mask6;
    n.resp_first_byte = resp_first_byte;
    note_push(n);
}

void hook_fc06_enabled(size_t btn, uint16_t value, bool pressed_was, bool pressed_now) {
    DiagNote n{};
    n.type = NoteType::Fc06Enabled;
    n.btn = btn;
    n.fc06_value = value;
    n.pressed_was = pressed_was;
    n.pressed_now = pressed_now;
    note_push(n);
}

static ModbusServerDiag g_modbus_diag{
    .fc16_label = hook_fc16_label,
    .fc02_read = hook_fc02_read,
    .fc06_enabled = hook_fc06_enabled,
};

const char* discard_str(DiscardReason d) {
    switch (d) {
    case DiscardReason::CrcFail:
        return "crc_fail";
    case DiscardReason::AccOverflow:
        return "acc_overflow";
    case DiscardReason::Incomplete:
        return "incomplete";
    case DiscardReason::WrongSlave:
        return "wrong_slave";
    case DiscardReason::ParseFail:
        return "parse_fail";
    case DiscardReason::NotForUs:
        return "not_for_us";
    default:
        return "none";
    }
}

uint32_t g_last_status_post_ms = 0;

bool status_post_allowed(bool force) {
    const uint32_t now = tick_ms_now();
    if (force) {
        g_last_status_post_ms = now;
        return true;
    }
    if (now - g_last_status_post_ms < app_config::kRs485DiagStatusMinMs) {
        return false;
    }
    g_last_status_post_ms = now;
    return true;
}

void log_record_to_status(const Record& r) {
    const bool force = (r.discard != DiscardReason::None);
    if (!status_post_allowed(force)) {
        return;
    }
    if (r.discard != DiscardReason::None) {
        status_line::postf("!%s sl%u fn%02X L%u", discard_str(r.discard),
                           static_cast<unsigned>(r.slave), static_cast<unsigned>(r.func),
                           static_cast<unsigned>(r.frame_len));
        return;
    }
    const bool ex = (r.flags & kFlagException) != 0;
    const bool tx = (r.flags & kFlagTxOk) != 0;
    status_line::postf("FC%02X @%u q%u %s%s %luus", static_cast<unsigned>(r.func),
                       static_cast<unsigned>(r.start_reg), static_cast<unsigned>(r.quantity),
                       ex ? "EX " : "", tx ? "TX" : "--",
                       static_cast<unsigned long>(r.rx_to_tx_us));
}

void log_note_to_status(const DiagNote& n) {
    if (!status_post_allowed(false)) {
        return;
    }
    switch (n.type) {
    case NoteType::Fc16Label: {
        char snippet[16]{};
        size_t ncopy = n.payload_len;
        if (ncopy > sizeof(snippet) - 1) {
            ncopy = sizeof(snippet) - 1;
        }
        for (size_t i = 0; i < ncopy; ++i) {
            const uint8_t b = n.payload8[i];
            snippet[i] = (b >= 0x20 && b < 0x7F) ? static_cast<char>(b) : '.';
        }
        snippet[ncopy] = '\0';
        status_line::postf("Lbl%u %s u%d ap%d clr%u \"%s\"", static_cast<unsigned>(n.btn + 1),
                           n.utf8_result == 0 ? "OK" : "BAD", n.model_applied ? 1 : 0,
                           static_cast<unsigned>(n.tail_cleared_from), snippet);
        break;
    }
    case NoteType::Fc02Read:
        status_line::postf("In @%u q%u m=0x%02X b=0x%02X", static_cast<unsigned>(n.start),
                           static_cast<unsigned>(n.qty), static_cast<unsigned>(n.mask6),
                           static_cast<unsigned>(n.resp_first_byte));
        break;
    case NoteType::Fc06Enabled:
        status_line::postf("En%u=%u p%d>%d", static_cast<unsigned>(n.btn + 1),
                           static_cast<unsigned>(n.fc06_value), n.pressed_was ? 1 : 0,
                           n.pressed_now ? 1 : 0);
        break;
    case NoteType::LvglLabel:
        status_line::postf("UI lbl %u", static_cast<unsigned>(n.btn + 1));
        break;
    }
}

void print_summary_to_status() {
    status_line::postf(
        "Sum crc%llu ovf%llu acc%llu lv%llu",
        static_cast<unsigned long long>(g_crc_fail_total.load()),
        static_cast<unsigned long long>(g_uart_fifo_ovf.load() + g_uart_buffer_full.load()),
        static_cast<unsigned long long>(g_acc_overflow_total.load()),
        static_cast<unsigned long long>(g_lvgl_lock_timeout.load()));
}

void diag_task(void*) {
    uint32_t last_summary = tick_ms_now();
    for (;;) {
        board::uart_consume_events();
        // Do not call esp_lcd_touch_read_data here — GT911 I2C is owned by esp_lv_adapter.

        uint32_t r = g_ring_read.load(std::memory_order_acquire);
        const uint32_t w = g_ring_write.load(std::memory_order_acquire);
        Record last_rec{};
        bool have_rec = false;
        for (unsigned i = 0; i < 8 && r != w; ++i) {
            last_rec = g_ring[r % kRingSize];
            have_rec = true;
            r++;
            g_ring_read.store(r, std::memory_order_release);
        }
        if (have_rec) {
            log_record_to_status(last_rec);
        }

        {
            std::lock_guard<std::mutex> lock(g_note_mu);
            uint32_t nr = g_note_read.load(std::memory_order_acquire);
            const uint32_t nw = g_note_write.load(std::memory_order_acquire);
            DiagNote last_note{};
            bool have_note = false;
            for (unsigned i = 0; i < 8 && nr != nw; ++i) {
                last_note = g_notes[nr % kNoteSize];
                have_note = true;
                nr++;
                g_note_read.store(nr, std::memory_order_release);
            }
            if (have_note) {
                log_note_to_status(last_note);
            }
        }

        const uint32_t now = tick_ms_now();
        if (now - last_summary >= 10000) {
            print_summary_to_status();
            last_summary = now;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

} // namespace

void start() {
    xTaskCreatePinnedToCore(diag_task, "rs485_diag", 4096, nullptr, 2, nullptr, 0);
}

void register_modbus_hooks() {
    modbus_register_server_set_diag(&g_modbus_diag);
}

void push_frame(uint32_t tick_ms, uint8_t slave, uint8_t func, uint16_t start_reg, uint16_t quantity,
                uint16_t frame_len, uint16_t flags, uint8_t extra_byte, uint32_t rx_to_tx_us) {
    Record rec{};
    rec.tick_ms = tick_ms;
    rec.slave = slave;
    rec.func = func;
    rec.start_reg = start_reg;
    rec.quantity = quantity;
    rec.frame_len = frame_len;
    rec.flags = flags;
    rec.extra = extra_byte;
    rec.rx_to_tx_us = rx_to_tx_us;
    ring_push(rec);
}

void push_discard(DiscardReason reason, uint32_t tick_ms, uint8_t slave, uint8_t func,
                  uint16_t frame_len) {
    Record rec{};
    rec.tick_ms = tick_ms;
    rec.slave = slave;
    rec.func = func;
    rec.frame_len = frame_len;
    rec.discard = reason;
    ring_push(rec);
}

void note_tx_result(uint16_t, uint8_t, uint32_t) {}

void inc_crc_fail() {
    g_crc_fail_total.fetch_add(1, std::memory_order_relaxed);
}

void inc_uart_fifo_ovf() {
    g_uart_fifo_ovf.fetch_add(1, std::memory_order_relaxed);
}

void inc_uart_buffer_full() {
    g_uart_buffer_full.fetch_add(1, std::memory_order_relaxed);
}

void inc_uart_frame_err() {
    g_uart_frame_err.fetch_add(1, std::memory_order_relaxed);
}

void inc_uart_parity_err() {
    g_uart_parity_err.fetch_add(1, std::memory_order_relaxed);
}

void inc_acc_overflow() {
    g_acc_overflow_total.fetch_add(1, std::memory_order_relaxed);
}

void inc_lvgl_lock_timeout() {
    g_lvgl_lock_timeout.fetch_add(1, std::memory_order_relaxed);
}

void inc_gt911_read_err() {
    g_gt911_read_err.fetch_add(1, std::memory_order_relaxed);
}

void note_lvgl_label_applied(size_t button_index) {
    DiagNote n{};
    n.type = NoteType::LvglLabel;
    n.btn = button_index;
    note_push(n);
}

} // namespace rs485_diag

#endif // APP_RS485_DIAG_ENABLED