#include "button_model.h"
#include "modbus_map.h"
#include "modbus_register_server.h"
#include "modbus_rtu.h"

#include <cassert>
#include <cstdint>
#include <vector>

namespace {

uint8_t fc02_data_byte(const std::vector<uint8_t>& frame) {
    assert(frame.size() >= 5);
    assert(frame[1] == 0x02);
    assert(frame[2] == 1);
    return frame[3];
}

void fc02_request(panel::ModbusRegisterServer& srv, uint16_t start, uint16_t qty, uint8_t& data_byte,
                  bool expect_ok) {
    panel::ModbusRequest req{};
    req.slave = 17;
    req.function = 0x02;
    req.start_reg = start;
    req.quantity = qty;
    std::vector<uint8_t> out;
    uint8_t ex = 0;
    const auto r = srv.process(17, req, out, ex);
    if (expect_ok) {
        assert(r == panel::ModbusProcessResult::Handled);
        data_byte = fc02_data_byte(out);
    } else {
        assert(r == panel::ModbusProcessResult::Exception);
        assert(!out.empty());
        assert(out[1] == static_cast<uint8_t>(0x02 | 0x80));
        assert(out[2] == ex);
    }
}

} // namespace

int run_modbus_discrete_tests() {
    panel::ButtonModel model;
    panel::ModbusRegisterServer srv(model);

    model.on_pressed(1);
    model.on_pressed(5);

    uint8_t b = 0;
    fc02_request(srv, 0, 6, b, true);
    assert(b == 0x22);

    fc02_request(srv, 1, 5, b, true);
    assert(b == 0x11);

    model.on_released(1);
    model.on_released(5);
    fc02_request(srv, 0, 6, b, true);
    assert(b == 0x00);

    panel::ModbusRequest bad{};
    bad.slave = 17;
    bad.function = 0x02;
    bad.start_reg = 6;
    bad.quantity = 1;
    std::vector<uint8_t> out;
    uint8_t ex = 0;
    assert(srv.process(17, bad, out, ex) == panel::ModbusProcessResult::Exception);
    assert(ex == 0x02);

    bad.start_reg = 0;
    bad.quantity = 0;
    assert(srv.process(17, bad, out, ex) == panel::ModbusProcessResult::Exception);
    assert(ex == 0x03);

    bad.quantity = 126;
    assert(srv.process(17, bad, out, ex) == panel::ModbusProcessResult::Exception);
    assert(ex == 0x03);

    model.on_pressed(0);
    model.set_enabled(0, false);
    assert(!model.snapshot(0).pressed);
    fc02_request(srv, 0, 1, b, true);
    assert(b == 0x00);

    out.clear();
    bad.slave = 0;
    bad.quantity = 6;
    bad.start_reg = 0;
    assert(srv.process(17, bad, out, ex) == panel::ModbusProcessResult::NotForUs);

    return 0;
}