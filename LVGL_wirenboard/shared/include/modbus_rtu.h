#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace panel {

struct ModbusRequest {
    uint8_t slave = 0;
    uint8_t function = 0;
    uint16_t start_reg = 0;
    uint16_t quantity = 0;
    /// FC06
    uint16_t write_single_value = 0;
    /// FC16
    std::vector<uint16_t> write_values;
};

struct ModbusResponse {
    uint8_t slave = 0;
    uint8_t function = 0;
    std::vector<uint8_t> pdu_tail;
};

uint16_t modbus_crc16(const uint8_t* data, size_t len);

bool modbus_verify_crc(const uint8_t* frame, size_t len);

/// Parse RTU frame including slave 0xFD. Returns nullopt on CRC/length errors.
std::optional<ModbusRequest> modbus_parse_request(const uint8_t* frame, size_t frame_len);

/// Build RTU response (includes CRC).
std::vector<uint8_t> modbus_build_response(const ModbusResponse& rsp);

/// Golden helpers for FC03/04 read responses (PDU only without CRC).
std::vector<uint8_t> modbus_encode_read_response(uint8_t slave, uint8_t function,
                                                  const uint16_t* values, size_t count);

std::vector<uint8_t> modbus_encode_exception(uint8_t slave, uint8_t function, uint8_t code);

/// FC02 read discrete inputs response (data bits: first requested input at bit 0).
std::vector<uint8_t> modbus_encode_discrete_read_response(uint8_t slave, const uint8_t* data_bytes,
                                                          size_t byte_count);

} // namespace panel