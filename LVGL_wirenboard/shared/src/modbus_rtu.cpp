#include "modbus_rtu.h"

namespace panel {

uint16_t modbus_crc16(const uint8_t* data, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            if (crc & 1) {
                crc = static_cast<uint16_t>((crc >> 1) ^ 0xA001);
            } else {
                crc = static_cast<uint16_t>(crc >> 1);
            }
        }
    }
    return crc;
}

bool modbus_verify_crc(const uint8_t* frame, size_t len) {
    if (len < 4) {
        return false;
    }
    const uint16_t got = static_cast<uint16_t>(frame[len - 2] | (frame[len - 1] << 8));
    const uint16_t calc = modbus_crc16(frame, len - 2);
    return got == calc;
}

std::optional<ModbusRequest> modbus_parse_request(const uint8_t* frame, const size_t frame_len) {
    if (frame_len < 4 || !modbus_verify_crc(frame, frame_len)) {
        return std::nullopt;
    }
    ModbusRequest req{};
    req.slave = frame[0];
    req.function = frame[1];
    const size_t pdu_len = frame_len - 2;
    if (req.function == 0x02 || req.function == 0x03 || req.function == 0x04) {
        if (pdu_len < 6) {
            return std::nullopt;
        }
        req.start_reg = static_cast<uint16_t>((frame[2] << 8) | frame[3]);
        req.quantity = static_cast<uint16_t>((frame[4] << 8) | frame[5]);
        return req;
    }
    if (req.function == 0x06) {
        if (pdu_len < 6) {
            return std::nullopt;
        }
        req.start_reg = static_cast<uint16_t>((frame[2] << 8) | frame[3]);
        req.write_single_value = static_cast<uint16_t>((frame[4] << 8) | frame[5]);
        req.quantity = 1;
        return req;
    }
    if (req.function == 0x10) {
        if (pdu_len < 7) {
            return std::nullopt;
        }
        req.start_reg = static_cast<uint16_t>((frame[2] << 8) | frame[3]);
        req.quantity = static_cast<uint16_t>((frame[4] << 8) | frame[5]);
        const uint8_t byte_count = frame[6];
        if (pdu_len < static_cast<size_t>(7 + byte_count)) {
            return std::nullopt;
        }
        if (byte_count != req.quantity * 2) {
            return std::nullopt;
        }
        req.write_values.resize(req.quantity);
        for (uint16_t i = 0; i < req.quantity; ++i) {
            const size_t off = 7 + i * 2;
            req.write_values[i] =
                static_cast<uint16_t>((frame[off] << 8) | frame[off + 1]);
        }
        return req;
    }
    return std::nullopt;
}

std::vector<uint8_t> modbus_build_response(const ModbusResponse& rsp) {
    std::vector<uint8_t> out;
    out.push_back(rsp.slave);
    out.push_back(rsp.function);
    out.insert(out.end(), rsp.pdu_tail.begin(), rsp.pdu_tail.end());
    const uint16_t crc = modbus_crc16(out.data(), out.size());
    out.push_back(static_cast<uint8_t>(crc & 0xFF));
    out.push_back(static_cast<uint8_t>(crc >> 8));
    return out;
}

std::vector<uint8_t> modbus_encode_read_response(uint8_t slave, uint8_t function,
                                                  const uint16_t* values, size_t count) {
    ModbusResponse rsp{};
    rsp.slave = slave;
    rsp.function = function;
    rsp.pdu_tail.push_back(static_cast<uint8_t>(count * 2));
    for (size_t i = 0; i < count; ++i) {
        rsp.pdu_tail.push_back(static_cast<uint8_t>(values[i] >> 8));
        rsp.pdu_tail.push_back(static_cast<uint8_t>(values[i] & 0xFF));
    }
    return modbus_build_response(rsp);
}

std::vector<uint8_t> modbus_encode_discrete_read_response(uint8_t slave, const uint8_t* data_bytes,
                                                         const size_t byte_count) {
    ModbusResponse rsp{};
    rsp.slave = slave;
    rsp.function = 0x02;
    rsp.pdu_tail.push_back(static_cast<uint8_t>(byte_count));
    rsp.pdu_tail.insert(rsp.pdu_tail.end(), data_bytes, data_bytes + byte_count);
    return modbus_build_response(rsp);
}

std::vector<uint8_t> modbus_encode_exception(uint8_t slave, uint8_t function, uint8_t code) {
    ModbusResponse rsp{};
    rsp.slave = slave;
    rsp.function = static_cast<uint8_t>(function | 0x80);
    rsp.pdu_tail.push_back(code);
    return modbus_build_response(rsp);
}

} // namespace panel