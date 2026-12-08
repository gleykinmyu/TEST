#include "fast_modbus.h"

#include "modbus_map.h"
#include "modbus_rtu.h"

#include <algorithm>
#include <cstring>

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG && !defined(WB_MASTER_ACTIVITY_TEST)
extern "C" void panel_fast_modbus_latency_dedup_skip() __attribute__((weak));
extern "C" void panel_fast_modbus_latency_dedup_skip() {}
#endif

namespace panel {
namespace {
} // namespace

FastModbusEngine::FastModbusEngine(ButtonModel& model, uint8_t server_id)
    : model_(model), server_id_(server_id) {}

size_t FastModbusEngine::queue_depth() const {
    std::lock_guard lock(mutex_);
    return queue_.size();
}

bool FastModbusEngine::in_flight_active() const {
    std::lock_guard lock(mutex_);
    return in_flight_valid_;
}

size_t FastModbusEngine::subscription_count() const {
    std::lock_guard lock(mutex_);
    return sub_count_;
}

std::vector<uint8_t> FastModbusEngine::build_restart_event_frame() const {
    std::vector<uint8_t> pdu{kFastModbusBroadcastAddr, kFuncVendor, kSubRestart, server_id_};
    const uint16_t crc = modbus_crc16(pdu.data(), pdu.size());
    pdu.push_back(static_cast<uint8_t>(crc & 0xFF));
    pdu.push_back(static_cast<uint8_t>(crc >> 8));
    return pdu;
}

uint8_t FastModbusEngine::priority_for(const SubKey& key) const {
    for (size_t i = 0; i < sub_count_; ++i) {
        if (sub_keys_[i] == key) {
            return sub_pri_[i];
        }
    }
    return 0;
}

uint8_t FastModbusEngine::subscription_priority(const uint8_t event_type,
                                              const uint16_t reg_addr) const {
    return priority_for(SubKey{event_type, reg_addr});
}

void FastModbusEngine::apply_event_config(const uint8_t* payload, const size_t len) {
    size_t off = 0;
    while (off + 4 <= len) {
        const uint8_t type = payload[off];
        const uint16_t addr = static_cast<uint16_t>((payload[off + 1] << 8) | payload[off + 2]);
        const uint8_t count = payload[off + 3];
        off += 4;
        if (off + count > len) {
            break;
        }
        for (uint8_t i = 0; i < count; ++i) {
            const uint8_t pri = payload[off + i];
            const SubKey key{type, static_cast<uint16_t>(addr + i)};
            bool found = false;
            for (size_t j = 0; j < sub_count_; ++j) {
                if (sub_keys_[j] == key) {
                    sub_pri_[j] = pri;
                    found = true;
                    break;
                }
            }
            if (!found && sub_count_ < kSubSlots) {
                sub_keys_[sub_count_] = key;
                sub_pri_[sub_count_] = pri;
                sub_count_++;
            }
        }
        off += count;
    }
}

std::vector<uint8_t> FastModbusEngine::build_event_config_response(
    const uint8_t slave_id, const uint8_t* request_payload, const size_t payload_len) {
    std::vector<uint8_t> masks;
    size_t off = 0;
    while (off + 4 <= payload_len) {
        const uint8_t count = request_payload[off + 3];
        off += 4;
        if (off + count > payload_len) {
            break;
        }
        const size_t bytes = (static_cast<size_t>(count) + 7) / 8;
        for (size_t b = 0; b < bytes; ++b) {
            uint8_t mask = 0;
            for (uint8_t bit = 0; bit < 8 && static_cast<size_t>(bit) + b * 8 < count; ++bit) {
                const uint8_t pri = request_payload[off + b * 8 + bit];
                if (pri == 1 || pri == 2) {
                    mask |= static_cast<uint8_t>(1u << bit);
                }
            }
            masks.push_back(mask);
        }
        off += count;
    }
    std::vector<uint8_t> pdu;
    pdu.push_back(slave_id);
    pdu.push_back(kFuncVendor);
    pdu.push_back(kSubEventConfig);
    pdu.push_back(static_cast<uint8_t>(masks.size()));
    pdu.insert(pdu.end(), masks.begin(), masks.end());
    const uint16_t crc = modbus_crc16(pdu.data(), pdu.size());
    pdu.push_back(static_cast<uint8_t>(crc & 0xFF));
    pdu.push_back(static_cast<uint8_t>(crc >> 8));
    return pdu;
}

bool FastModbusEngine::event_value_equals(const RegEvent& ev, const uint8_t data_len,
                                          const uint8_t* data) const {
    if (ev.data_len != data_len) {
        return false;
    }
    return std::memcmp(ev.data, data, data_len) == 0;
}

void FastModbusEngine::try_enqueue(const SubKey& key, const uint8_t data_len, const uint8_t* data,
                                   const uint8_t priority) {
    if (priority == 0) {
        return;
    }
    for (const auto& q : queue_) {
        if (q.type == key.type && q.id == key.addr && event_value_equals(q, data_len, data)) {
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG && !defined(WB_MASTER_ACTIVITY_TEST)
            panel_fast_modbus_latency_dedup_skip();
#endif
            return;
        }
    }
    if (in_flight_valid_) {
        for (const auto& f : in_flight_) {
            if (f.type == key.type && f.id == key.addr && event_value_equals(f, data_len, data)) {
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG && !defined(WB_MASTER_ACTIVITY_TEST)
                panel_fast_modbus_latency_dedup_skip();
#endif
                return;
            }
        }
    }
    RegEvent ev{};
    ev.type = key.type;
    ev.id = key.addr;
    ev.data_len = data_len;
    ev.priority = priority;
    std::memcpy(ev.data, data, data_len);
    queue_.push_back(ev);
}

void FastModbusEngine::notify_press_counter_event(const size_t button_index, const uint16_t counter) {
    if (button_index >= kButtonCount) {
        return;
    }
    std::lock_guard lock(mutex_);
    const SubKey key{kFastEventTypeInput, input_click_counter_reg(button_index)};
    const uint8_t pri = priority_for(key);
    uint8_t buf[2];
    buf[0] = static_cast<uint8_t>(counter & 0xFF);
    buf[1] = static_cast<uint8_t>(counter >> 8);
    try_enqueue(key, 2, buf, pri);
}

void FastModbusEngine::notify_discrete_input_event(const size_t button_index,
                                                   const bool fc02_value) {
    if (button_index >= kButtonCount) {
        return;
    }
    std::lock_guard lock(mutex_);
    const SubKey key{kFastEventTypeDiscrete, discrete_input_reg(button_index)};
    const uint8_t pri = priority_for(key);
    const uint8_t b = fc02_value ? 1u : 0u;
    try_enqueue(key, 1, &b, pri);
}

void FastModbusEngine::process_poll_ack(const uint8_t* frame, const size_t frame_len) {
    if (frame_len < 8) {
        return;
    }
    const uint8_t ack_slave = frame[5];
    const uint8_t ack_flag = frame[6];
    if (ack_slave != server_id_ || !in_flight_valid_) {
        return;
    }
    if (ack_flag == in_flight_flag_) {
        in_flight_.clear();
        in_flight_valid_ = false;
        retry_count_ = 0;
    }
}

std::vector<uint8_t> FastModbusEngine::build_events_response(
    const std::vector<RegEvent>& events) const {
    std::vector<uint8_t> payload;
    for (const auto& ev : events) {
        payload.push_back(ev.data_len);
        payload.push_back(ev.type);
        payload.push_back(static_cast<uint8_t>(ev.id >> 8));
        payload.push_back(static_cast<uint8_t>(ev.id & 0xFF));
        payload.insert(payload.end(), ev.data, ev.data + ev.data_len);
    }
    const uint8_t unsent = static_cast<uint8_t>(queue_.size() + (in_flight_valid_ ? in_flight_.size() : 0));
    std::vector<uint8_t> pdu;
    pdu.push_back(server_id_);
    pdu.push_back(kFuncVendor);
    pdu.push_back(kRspData);
    pdu.push_back(packet_flag_);
    pdu.push_back(unsent);
    pdu.push_back(static_cast<uint8_t>(payload.size()));
    pdu.insert(pdu.end(), payload.begin(), payload.end());
    const uint16_t crc = modbus_crc16(pdu.data(), pdu.size());
    pdu.push_back(static_cast<uint8_t>(crc & 0xFF));
    pdu.push_back(static_cast<uint8_t>(crc >> 8));
    return pdu;
}

std::vector<uint8_t> FastModbusEngine::build_no_events_response() const {
    std::vector<uint8_t> pdu{kFastModbusBroadcastAddr, kFuncVendor, kRspAck};
    const uint16_t crc = modbus_crc16(pdu.data(), pdu.size());
    pdu.push_back(static_cast<uint8_t>(crc & 0xFF));
    pdu.push_back(static_cast<uint8_t>(crc >> 8));
    return pdu;
}

std::optional<std::vector<uint8_t>> FastModbusEngine::handle_poll(const uint8_t* frame,
                                                                  const size_t frame_len) {
    process_poll_ack(frame, frame_len);

    std::vector<RegEvent> send_now;
    if (in_flight_valid_) {
        send_now = in_flight_;
        if (retry_count_ < 255) {
            retry_count_++;
        }
    } else if (!queue_.empty()) {
        send_now.push_back(queue_.front());
        queue_.erase(queue_.begin());
        packet_flag_ ^= 1;
        in_flight_ = send_now;
        in_flight_flag_ = packet_flag_;
        in_flight_valid_ = true;
        retry_count_ = 0;
    }

    if (send_now.empty()) {
        return build_no_events_response();
    }
    return build_events_response(send_now);
}

std::optional<std::vector<uint8_t>> FastModbusEngine::handle_event_config(
    const uint8_t frame_slave, const uint8_t* frame, const size_t frame_len) {
    if (frame_len < 6) {
        return std::nullopt;
    }
    const uint8_t cfg_len = frame[3];
    if (frame_len < static_cast<size_t>(4 + cfg_len + 2)) {
        return std::nullopt;
    }
    apply_event_config(frame + 4, cfg_len);
    return build_event_config_response(frame_slave, frame + 4, cfg_len);
}

std::optional<FastModbusEngine::PduResponse> FastModbusEngine::handle_pdu(
    const uint8_t frame_slave, const uint8_t request_address, const uint8_t* pdu,
    const size_t pdu_len, uint8_t* out, const size_t out_cap) {
    if (pdu == nullptr || out == nullptr || pdu_len == 0 || out_cap == 0) {
        return std::nullopt;
    }
    if (pdu_len > 247) {
        return std::nullopt;
    }
    const size_t adu_len = pdu_len + 3;
    uint8_t adu[250];
    if (adu_len > sizeof(adu)) {
        return std::nullopt;
    }
    adu[0] = request_address;
    std::memcpy(adu + 1, pdu, pdu_len);
    const uint16_t crc = modbus_crc16(adu, 1 + pdu_len);
    adu[1 + pdu_len] = static_cast<uint8_t>(crc & 0xFF);
    adu[2 + pdu_len] = static_cast<uint8_t>(crc >> 8);

    const auto rsp = handle_frame(frame_slave, adu, adu_len);
    if (!rsp.has_value() || rsp->size() < 4) {
        return std::nullopt;
    }
    if (!modbus_verify_crc(rsp->data(), rsp->size())) {
        return std::nullopt;
    }
    const size_t rsp_pdu_len = rsp->size() - 3;
    if (rsp_pdu_len > out_cap || rsp_pdu_len > 250) {
        return std::nullopt;
    }
    std::memcpy(out, rsp->data() + 1, rsp_pdu_len);
    return PduResponse{rsp->front(), rsp_pdu_len};
}

std::optional<std::vector<uint8_t>> FastModbusEngine::handle_frame(const uint8_t frame_slave,
                                                                   const uint8_t* frame,
                                                                   const size_t frame_len) {
    std::lock_guard lock(mutex_);
    if (frame_len < 5 || !modbus_verify_crc(frame, frame_len)) {
        return std::nullopt;
    }
    if (frame[1] != kFuncVendor) {
        return std::nullopt;
    }
    const bool broadcast = frame_slave == kFastModbusBroadcastAddr;
    const bool ours = broadcast || frame_slave == server_id_;
    if (!ours) {
        return std::nullopt;
    }

    const uint8_t sub = frame[2];
    if (sub == kSubEventConfig && frame_slave == server_id_) {
        return handle_event_config(frame_slave, frame, frame_len);
    }
    if (sub == kSubPoll && broadcast) {
        return handle_poll(frame, frame_len);
    }
    if (sub == kSubRestart) {
        return std::nullopt;
    }
    return std::nullopt;
}

Fc46UnicastResult fast_modbus_fc46_unicast(FastModbusEngine& engine, const uint8_t own_id,
                                           const uint8_t request_address, const uint8_t* pdu,
                                           const size_t pdu_len, uint8_t* out,
                                           const size_t out_cap) {
    if (request_address == 0) {
        return Fc46UnicastResult{false, 0, 0};
    }
    if (pdu == nullptr || pdu_len < 3 || pdu[0] != FastModbusEngine::kFuncVendor) {
        return Fc46UnicastResult{false, kFc46ExIllegalDataValue, 0};
    }
    if (pdu[1] != FastModbusEngine::kSubEventConfig) {
        return Fc46UnicastResult{false, kFc46ExIllegalFunction, 0};
    }
    const auto rsp =
        engine.handle_pdu(request_address, request_address, pdu, pdu_len, out, out_cap);
    if (!rsp.has_value()) {
        return Fc46UnicastResult{false, kFc46ExIllegalDataValue, 0};
    }
    if (rsp->address != own_id) {
        return Fc46UnicastResult{false, kFc46ExSlaveDeviceFailure, 0};
    }
    return Fc46UnicastResult{true, 0, rsp->pdu_len};
}

} // namespace panel