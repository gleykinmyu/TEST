#include "modbus_rtu.h"

#include <cassert>
#include <span>
#include <vector>

namespace {

std::vector<uint8_t> with_crc(const std::vector<uint8_t>& pdu) {
    std::vector<uint8_t> f = pdu;
    const uint16_t crc = panel::modbus_crc16(f.data(), f.size());
    f.push_back(static_cast<uint8_t>(crc & 0xFF));
    f.push_back(static_cast<uint8_t>(crc >> 8));
    return f;
}

} // namespace

int run_modbus_rtu_tests() {
    {
        const std::vector<uint8_t> pdu = {0x11, 0x03, 0x00, 0x00, 0x00, 0x06};
        const auto frame = with_crc(pdu);
        const auto req = panel::modbus_parse_request(frame.data(), frame.size());
        assert(req.has_value());
        assert(req->slave == 0x11);
        assert(req->function == 0x03);
        assert(req->start_reg == 0);
        assert(req->quantity == 6);
    }
    {
        const std::vector<uint8_t> pdu = {0xFD, 0x04, 0x00, 0x00, 0x00, 0x09};
        const auto frame = with_crc(pdu);
        const auto req = panel::modbus_parse_request(frame.data(), frame.size());
        assert(req.has_value());
        assert(req->slave == 0xFD);
    }
    {
        const uint16_t vals[] = {1, 2, 3};
        auto rsp = panel::modbus_encode_read_response(0x11, 0x04, vals, 3);
        assert(panel::modbus_verify_crc(rsp.data(), rsp.size()));
        assert(rsp[0] == 0x11 && rsp[1] == 0x04 && rsp[2] == 6);
    }
    return 0;
}