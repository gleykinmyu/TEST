#pragma once

#include <cstddef>
#include <cstdint>

#if defined(APP_DISPLAY_DIAG) && APP_DISPLAY_DIAG

namespace ui_trace {

enum class EventType : uint8_t {
    LocalColorWrite = 1,
    ModbusFc06Color = 2,
    SyncColorApplied = 3,
    SyncLabelApplied = 4,
    SyncEnabledApplied = 5,
    RefrReady = 6,
    VsyncIsr = 7,
    BounceEmptyIsr = 8,
    ModbusFrameSlave = 9,
};

struct Event {
    uint32_t t_us = 0;
    EventType type = EventType::RefrReady;
    uint16_t arg0 = 0;
    uint16_t arg1 = 0;
};

void reset();

void note_local_color_write(uint8_t button, uint8_t color_index);
void note_modbus_fc06_color(uint8_t button, uint16_t reg_value);
void note_sync_color_applied(uint8_t button, uint8_t color_index);
bool consume_pending_local_color();
void note_sync_label_applied(uint8_t button);
void note_sync_enabled_applied(uint8_t button, bool enabled);
void note_modbus_slave_frame();

void on_refr_ready();
void on_vsync_isr();
void on_bounce_empty_isr();

const Event* snapshot_ring(size_t& count);
uint32_t vsync_count();
uint32_t refr_ready_count();
uint32_t bounce_empty_count();
uint32_t last_refr_ready_us();
uint32_t last_vsync_us();
uint32_t last_local_color_us();
uint32_t last_modbus_color_us();

} // namespace ui_trace

#else

namespace ui_trace {

inline void reset() {}
inline void note_local_color_write(uint8_t, uint8_t) {}
inline void note_modbus_fc06_color(uint8_t, uint16_t) {}
inline void note_sync_color_applied(uint8_t, uint8_t) {}
inline bool consume_pending_local_color() { return false; }
inline void note_sync_label_applied(uint8_t) {}
inline void note_sync_enabled_applied(uint8_t, bool) {}
inline void note_modbus_slave_frame() {}
inline void on_refr_ready() {}
inline void on_vsync_isr() {}
inline void on_bounce_empty_isr() {}
inline uint32_t vsync_count() { return 0; }
inline uint32_t refr_ready_count() { return 0; }
inline uint32_t bounce_empty_count() { return 0; }
inline uint32_t last_refr_ready_us() { return 0; }
inline uint32_t last_vsync_us() { return 0; }
inline uint32_t last_local_color_us() { return 0; }
inline uint32_t last_modbus_color_us() { return 0; }

} // namespace ui_trace

#endif