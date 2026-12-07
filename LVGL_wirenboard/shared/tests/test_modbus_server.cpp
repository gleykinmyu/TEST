#include "modbus_register_server.h"
#include "modbus_map.h"

#include <cassert>
#include <vector>

int run_modbus_server_tests() {
    panel::ButtonModel model;
    panel::ModbusRegisterServer srv(model);
    constexpr uint8_t slave = 17;

    panel::ModbusRequest req{};
    req.slave = slave;
    req.function = 0x04;
    req.start_reg = 0;
    req.quantity = 9;
    std::vector<uint8_t> out;
    uint8_t ex = 0;
    const auto r = srv.process(slave, req, out, ex);
    assert(r == panel::ModbusProcessResult::Handled);
    assert(!out.empty());

    req.function = 0x06;
    req.start_reg = panel::holding_color_reg(0);
    req.write_single_value = 99;
    out.clear();
    const auto bad = srv.process(slave, req, out, ex);
    assert(bad == panel::ModbusProcessResult::Exception);

    req.write_single_value = 2;
    const auto ok = srv.process(slave, req, out, ex);
    assert(ok == panel::ModbusProcessResult::Handled);
    assert(model.snapshot(0).color_index == 2);
    return 0;
}