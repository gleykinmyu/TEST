#if defined(APP_DISPLAY_DIAG) && APP_DISPLAY_DIAG

#include "ui_trace.hpp"

#include "esp_timer.h"

#include <atomic>
#include <cstring>

namespace ui_trace {
namespace {

constexpr size_t kRingCap = 64;

std::atomic<uint32_t> g_ring_write{0};
Event g_ring[kRingCap]{};

std::atomic<uint32_t> g_vsync_count{0};
std::atomic<uint32_t> g_refr_ready_count{0};
std::atomic<uint32_t> g_bounce_empty_count{0};
std::atomic<uint32_t> g_last_refr_ready_us{0};
std::atomic<uint32_t> g_last_vsync_us{0};
std::atomic<uint32_t> g_last_local_color_us{0};
std::atomic<uint32_t> g_last_modbus_color_us{0};

std::atomic<bool> g_pending_local_color{false};

void push_event(EventType type, uint16_t arg0, uint16_t arg1) {
    const uint32_t idx = g_ring_write.fetch_add(1, std::memory_order_relaxed);
    Event& slot = g_ring[idx % kRingCap];
    slot.t_us = static_cast<uint32_t>(esp_timer_get_time());
    slot.type = type;
    slot.arg0 = arg0;
    slot.arg1 = arg1;
}

} // namespace

void reset() {
    g_ring_write.store(0, std::memory_order_relaxed);
    g_vsync_count.store(0, std::memory_order_relaxed);
    g_refr_ready_count.store(0, std::memory_order_relaxed);
    g_bounce_empty_count.store(0, std::memory_order_relaxed);
    g_last_refr_ready_us.store(0, std::memory_order_relaxed);
    g_last_vsync_us.store(0, std::memory_order_relaxed);
    g_last_local_color_us.store(0, std::memory_order_relaxed);
    g_last_modbus_color_us.store(0, std::memory_order_relaxed);
    g_pending_local_color.store(false, std::memory_order_relaxed);
    std::memset(g_ring, 0, sizeof(g_ring));
}

void note_local_color_write(const uint8_t button, const uint8_t color_index) {
    g_pending_local_color.store(true, std::memory_order_release);
    const uint32_t t = static_cast<uint32_t>(esp_timer_get_time());
    g_last_local_color_us.store(t, std::memory_order_relaxed);
    push_event(EventType::LocalColorWrite, button, color_index);
}

void note_modbus_fc06_color(const uint8_t button, const uint16_t reg_value) {
    const uint32_t t = static_cast<uint32_t>(esp_timer_get_time());
    g_last_modbus_color_us.store(t, std::memory_order_relaxed);
    push_event(EventType::ModbusFc06Color, button, reg_value);
}

bool consume_pending_local_color() {
    return g_pending_local_color.exchange(false, std::memory_order_acq_rel);
}

void note_sync_color_applied(const uint8_t button, const uint8_t color_index) {
    const bool from_local = consume_pending_local_color();
    push_event(from_local ? EventType::LocalColorWrite : EventType::SyncColorApplied, button,
               color_index);
}

void note_sync_label_applied(const uint8_t button) {
    push_event(EventType::SyncLabelApplied, button, 0);
}

void note_sync_enabled_applied(const uint8_t button, const bool enabled) {
    push_event(EventType::SyncEnabledApplied, button, enabled ? 1 : 0);
}

void note_modbus_slave_frame() {
    push_event(EventType::ModbusFrameSlave, 0, 0);
}

void on_refr_ready() {
    g_refr_ready_count.fetch_add(1, std::memory_order_relaxed);
    g_last_refr_ready_us.store(static_cast<uint32_t>(esp_timer_get_time()),
                               std::memory_order_relaxed);
    push_event(EventType::RefrReady, 0, 0);
}

void on_vsync_isr() {
    g_vsync_count.fetch_add(1, std::memory_order_relaxed);
    g_last_vsync_us.store(static_cast<uint32_t>(esp_timer_get_time()), std::memory_order_relaxed);
}

void on_bounce_empty_isr() {
    g_bounce_empty_count.fetch_add(1, std::memory_order_relaxed);
}

const Event* snapshot_ring(size_t& count) {
    count = g_ring_write.load(std::memory_order_acquire);
    if (count > kRingCap) {
        count = kRingCap;
    }
    return g_ring;
}

uint32_t vsync_count() {
    return g_vsync_count.load(std::memory_order_relaxed);
}

uint32_t refr_ready_count() {
    return g_refr_ready_count.load(std::memory_order_relaxed);
}

uint32_t bounce_empty_count() {
    return g_bounce_empty_count.load(std::memory_order_relaxed);
}

uint32_t last_refr_ready_us() {
    return g_last_refr_ready_us.load(std::memory_order_relaxed);
}

uint32_t last_vsync_us() {
    return g_last_vsync_us.load(std::memory_order_relaxed);
}

uint32_t last_local_color_us() {
    return g_last_local_color_us.load(std::memory_order_relaxed);
}

uint32_t last_modbus_color_us() {
    return g_last_modbus_color_us.load(std::memory_order_relaxed);
}

} // namespace ui_trace

#endif