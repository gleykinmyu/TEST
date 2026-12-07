#include "fast_modbus.h"
#include "modbus_map.h"
#include "modbus_rtu.h"

#include <cassert>
#include <cstring>
#include <vector>

namespace {

std::vector<uint8_t> append_crc(std::vector<uint8_t> pdu) {
    const uint16_t crc = panel::modbus_crc16(pdu.data(), pdu.size());
    pdu.push_back(static_cast<uint8_t>(crc & 0xFF));
    pdu.push_back(static_cast<uint8_t>(crc >> 8));
    return pdu;
}

std::vector<uint8_t> poll_frame(uint8_t ack_slave = 0, uint8_t ack_flag = 0) {
    return append_crc({panel::kFastModbusBroadcastAddr, panel::FastModbusEngine::kFuncVendor,
                       panel::FastModbusEngine::kSubPoll, 0x00, 0x64, ack_slave, ack_flag});
}

std::vector<uint8_t> cfg_frame(uint8_t slave, const std::vector<uint8_t>& blocks) {
    std::vector<uint8_t> pdu{slave, panel::FastModbusEngine::kFuncVendor,
                             panel::FastModbusEngine::kSubEventConfig,
                             static_cast<uint8_t>(blocks.size())};
    pdu.insert(pdu.end(), blocks.begin(), blocks.end());
    return append_crc(pdu);
}

} // namespace

int run_fast_modbus_tests() {
    panel::ButtonModel model;
    panel::FastModbusEngine fm(model, 17);

    // 0x18: discrete 0 low + input 3 high; bitmask response
    const std::vector<uint8_t> cfg_blocks{
        panel::kFastEventTypeDiscrete, 0x00, 0x00, 0x01, 0x01,
        panel::kFastEventTypeInput,    0x00, 0x03, 0x01, 0x02,
    };
    const auto cfg = cfg_frame(17, cfg_blocks);
    const auto cfg_rsp = fm.handle_frame(17, cfg.data(), cfg.size());
    assert(cfg_rsp.has_value());
    assert(cfg_rsp->size() >= 7);
    assert((*cfg_rsp)[0] == 17);
    assert((*cfg_rsp)[2] == panel::FastModbusEngine::kSubEventConfig);

    assert(fm.subscription_priority(panel::kFastEventTypeDiscrete, 0) == 1);
    assert(fm.subscription_priority(panel::kFastEventTypeInput, 3) == 2);
  // same address different types: input reg 3 vs discrete 3
    assert(fm.subscription_priority(panel::kFastEventTypeDiscrete, 3) == 0);

    // disable discrete 0
    const std::vector<uint8_t> off_blocks{panel::kFastEventTypeDiscrete, 0x00, 0x00, 0x01, 0x00};
    const auto off = cfg_frame(17, off_blocks);
    (void)fm.handle_frame(17, off.data(), off.size());
    assert(fm.subscription_priority(panel::kFastEventTypeDiscrete, 0) == 0);

    // re-enable for event tests
    (void)fm.handle_frame(17, cfg.data(), cfg.size());

    fm.notify_discrete_input_event(0, true);
    fm.notify_discrete_input_event(0, true); // dedup

    auto rsp = fm.handle_frame(panel::kFastModbusBroadcastAddr, poll_frame().data(), poll_frame().size());
    assert(rsp.has_value());
    assert((*rsp)[0] == 17);
    assert((*rsp)[2] == panel::FastModbusEngine::kRspData);
    assert((*rsp)[6] == 0x01);
    assert((*rsp)[7] == panel::kFastEventTypeDiscrete);
    assert((*rsp)[8] == 0x00 && (*rsp)[9] == 0x00);
    assert((*rsp)[10] == 0x01);

    const uint8_t ack_flag = (*rsp)[3];
    fm.notify_discrete_input_event(0, false); // before ACK

    rsp = fm.handle_frame(panel::kFastModbusBroadcastAddr, poll_frame(17, ack_flag).data(),
                          poll_frame(17, ack_flag).size());
    assert(rsp.has_value());
    assert((*rsp)[2] == panel::FastModbusEngine::kRspData);
    assert((*rsp)[10] == 0x00);

    panel::FastModbusEngine fm_cnt(model, 17);
    const std::vector<uint8_t> cnt_cfg{panel::kFastEventTypeInput, 0x00, 0x03, 0x01, 0x02};
    (void)fm_cnt.handle_frame(17, cfg_frame(17, cnt_cfg).data(), cfg_frame(17, cnt_cfg).size());
    fm_cnt.notify_press_counter_event(0, 1);
    rsp = fm_cnt.handle_frame(panel::kFastModbusBroadcastAddr, poll_frame().data(), poll_frame().size());
    assert(rsp.has_value());
    assert((*rsp)[7] == panel::kFastEventTypeInput);
    assert((*rsp)[8] == 0x00 && (*rsp)[9] == 0x03);
    assert((*rsp)[10] == 0x01 && (*rsp)[11] == 0x00);

    panel::FastModbusEngine fm2(model, 7);
    fm2.notify_press_counter_event(0, 42);
    rsp = fm2.handle_frame(panel::kFastModbusBroadcastAddr, poll_frame().data(), poll_frame().size());
    assert(rsp.has_value());

    return 0;
}