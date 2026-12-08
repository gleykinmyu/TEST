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

    req.function = 0x03;
    req.start_reg = panel::holding_color_reg(0);
    req.quantity = 1;
    req.write_single_value = 0;
    out.clear();
    assert(srv.process(slave, req, out, ex) == panel::ModbusProcessResult::Handled);
    assert(out.size() >= 5);
    assert(out[1] == 0x03);

    req.function = 0x10;
    req.start_reg = panel::holding_label_reg(0, 0);
    req.quantity = 1;
    req.write_values = {0x0041};
    out.clear();
    assert(srv.process(slave, req, out, ex) == panel::ModbusProcessResult::Handled);

    req.start_reg = panel::holding_color_reg(0);
    assert(srv.process(slave, req, out, ex) == panel::ModbusProcessResult::Exception);
    assert(ex == 0x02);

    req.function = 0x03;
    req.start_reg = 0;
    req.quantity = 0;
    req.write_values.clear();
    assert(srv.process(slave, req, out, ex) == panel::ModbusProcessResult::Exception);
    assert(out.size() >= 3);
    assert(out[2] == 0x02);

    return 0;
}