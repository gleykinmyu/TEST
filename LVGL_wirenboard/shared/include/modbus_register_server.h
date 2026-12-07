#pragma once

#include "button_model.h"
#include "modbus_rtu.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace panel {

enum class ModbusProcessResult {
    NotForUs,
    Handled,
    Exception,
};

class ModbusRegisterServer {
public:
    explicit ModbusRegisterServer(ButtonModel& model);

    /// Process standard Modbus RTU request for configured `slave_id`. Broadcast 0xFD is NotForUs
    /// (handled by Fast Modbus).
    ModbusProcessResult process(uint8_t expected_slave, const ModbusRequest& req,
                                std::vector<uint8_t>& out_response, uint8_t& exception_code);

private:
    bool read_holding(uint16_t start, uint16_t qty, std::vector<uint16_t>& out) const;
    bool read_input(uint16_t start, uint16_t qty, std::vector<uint16_t>& out) const;
    /// FC02 discrete inputs; fills single-byte (or more) coil data with LSB = first requested bit.
    bool read_discrete(uint16_t start, uint16_t qty, std::vector<uint8_t>& out_coils,
                       uint8_t& ex_code) const;
    bool write_holding_single(uint16_t reg, uint16_t value, uint8_t& ex_code);
    bool write_holding_multi(uint16_t start, const std::vector<uint16_t>& values, uint8_t& ex_code);

    ButtonModel& model_;
};

} // namespace panel