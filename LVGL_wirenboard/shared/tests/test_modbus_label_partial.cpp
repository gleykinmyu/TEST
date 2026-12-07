#include "modbus_map.h"
#include "modbus_register_server.h"
#include "utf8_label.h"

#include <cassert>
#include <cstring>
#include <string>
#include <vector>

namespace {

std::vector<uint16_t> read_label_regs(panel::ModbusRegisterServer& srv, size_t btn) {
    panel::ModbusRequest req{};
    req.slave = 17;
    req.function = 0x03;
    req.start_reg = panel::holding_label_reg(btn, 0);
    req.quantity = static_cast<uint16_t>(panel::kLabelRegCount);
    std::vector<uint8_t> out;
    uint8_t ex = 0;
    const auto r = srv.process(17, req, out, ex);
    assert(r == panel::ModbusProcessResult::Handled);

    std::vector<uint16_t> regs;
    regs.reserve(panel::kLabelRegCount);
    assert(out.size() >= static_cast<size_t>(3 + panel::kLabelRegCount * 2));
    for (size_t i = 0; i < panel::kLabelRegCount; ++i) {
        const size_t off = 3 + i * 2;
        regs.push_back(static_cast<uint16_t>((out[off] << 8) | out[off + 1]));
    }
    return regs;
}

panel::ModbusProcessResult fc16_write(panel::ModbusRegisterServer& srv, size_t btn,
                                      const std::vector<uint16_t>& values) {
    panel::ModbusRequest req{};
    req.slave = 17;
    req.function = 0x10;
    req.start_reg = panel::holding_label_reg(btn, 0);
    req.quantity = static_cast<uint16_t>(values.size());
    req.write_values = values;
    std::vector<uint8_t> out;
    uint8_t ex = 0;
    return srv.process(17, req, out, ex);
}

} // namespace

int run_modbus_label_partial_tests() {
    panel::ButtonModel model;
    panel::ModbusRegisterServer srv(model);
    constexpr size_t btn = 0;

    const std::string long_label = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345";
    assert(long_label.size() == panel::kLabelByteLen);
    const panel::LabelRegs packed = panel::label_pack(long_label);
    std::vector<uint16_t> full_write(packed.data.begin(), packed.data.end());
    assert(fc16_write(srv, btn, full_write) == panel::ModbusProcessResult::Handled);
    assert(std::strcmp(model.snapshot(btn).label, long_label.c_str()) == 0);

    const std::string short_label = "OK";
    const std::vector<uint16_t> partial = panel::label_bytes_to_regs(
        reinterpret_cast<const uint8_t*>(short_label.data()), short_label.size());
    assert(partial.size() == 2);
    assert(fc16_write(srv, btn, partial) == panel::ModbusProcessResult::Handled);
    assert(std::string(model.snapshot(btn).label) == short_label);

    const std::vector<uint16_t> regs = read_label_regs(srv, btn);
    for (size_t i = short_label.size(); i < panel::kLabelRegCount; ++i) {
        assert(regs[i] == 0);
    }
    return 0;
}