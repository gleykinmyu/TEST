#pragma once

#include "button_model.h"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <vector>

namespace panel {

inline constexpr uint8_t kFastEventTypeCoil = 1;
inline constexpr uint8_t kFastEventTypeDiscrete = 2;
inline constexpr uint8_t kFastEventTypeHolding = 3;
inline constexpr uint8_t kFastEventTypeInput = 4;
inline constexpr uint8_t kFastEventTypeReboot = 0x0F;

/// Wiren Board Fast Modbus (broadcast 0xFD / unicast slave + function 0x46).
class FastModbusEngine {
public:
    static constexpr uint8_t kFuncVendor = 0x46;
    static constexpr uint8_t kSubPoll = 0x10;
    static constexpr uint8_t kSubEventConfig = 0x18;
    static constexpr uint8_t kSubRestart = 0x0F;
    static constexpr uint8_t kRspData = 0x11;
    static constexpr uint8_t kRspAck = 0x12;

    explicit FastModbusEngine(ButtonModel& model, uint8_t server_id);

    std::vector<uint8_t> build_restart_event_frame() const;

    /// Broadcast 0xFD or unicast @p frame_slave + 0x46.
    std::optional<std::vector<uint8_t>> handle_frame(uint8_t frame_slave, const uint8_t* rtu_frame,
                                                     size_t frame_len);

    bool ack_bit() const { return packet_flag_ != 0; }
    uint8_t last_retry_count() const { return retry_count_; }
    uint8_t retry_count() const { return retry_count_; }

    size_t queue_depth() const;
    bool in_flight_active() const;
    size_t subscription_count() const;

    void notify_press_counter_event(size_t button_index, uint16_t counter);
    void notify_discrete_input_event(size_t button_index, bool fc02_value);

    /// Host tests / 0x18 response builder.
    static std::vector<uint8_t> build_event_config_response(uint8_t slave_id,
                                                            const uint8_t* request_payload,
                                                            size_t payload_len);

    uint8_t subscription_priority(uint8_t event_type, uint16_t reg_addr) const;

private:
    struct RegEvent {
        uint8_t type = 0;
        uint16_t id = 0;
        uint8_t data_len = 0;
        uint8_t data[8]{};
        uint8_t priority = 1;
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        int64_t enqueue_us = 0;
#endif
    };

    struct SubKey {
        uint8_t type = 0;
        uint16_t addr = 0;
        bool operator==(const SubKey& o) const { return type == o.type && addr == o.addr; }
    };

    void apply_event_config(const uint8_t* payload, size_t len);
    std::optional<std::vector<uint8_t>> handle_poll(const uint8_t* frame, size_t frame_len);
    std::optional<std::vector<uint8_t>> handle_event_config(uint8_t frame_slave,
                                                            const uint8_t* frame, size_t frame_len);
    void process_poll_ack(const uint8_t* frame, size_t frame_len);
    void try_enqueue(const SubKey& key, uint8_t data_len, const uint8_t* data, uint8_t priority);
    bool event_value_equals(const RegEvent& ev, uint8_t data_len, const uint8_t* data) const;
    std::vector<uint8_t> build_events_response(const std::vector<RegEvent>& events) const;
    std::vector<uint8_t> build_no_events_response() const;
    uint8_t priority_for(const SubKey& key) const;

    ButtonModel& model_;
    uint8_t server_id_;
    uint8_t packet_flag_ = 0;
    uint8_t retry_count_ = 0;

    std::vector<RegEvent> queue_;
    std::vector<RegEvent> in_flight_;
    uint8_t in_flight_flag_ = 0;
    bool in_flight_valid_ = false;

    static constexpr size_t kSubSlots = 24;
    SubKey sub_keys_[kSubSlots]{};
    uint8_t sub_pri_[kSubSlots]{};
    size_t sub_count_ = 0;

    mutable std::mutex mutex_;
};

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
void fast_modbus_diag_note_dedup_skip();
void fast_modbus_diag_record_queue_dwell(int64_t dwell_us);
#endif

} // namespace panel