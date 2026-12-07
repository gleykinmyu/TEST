#include "modbus_register_server.h"

#include "modbus_diag.h"
#include "modbus_hooks.h"
#include "palette.h"
#include "utf8_label.h"

#include <array>
#include <cstring>

namespace {

ModbusServerDiag* g_server_diag = nullptr;
panel::ModbusEnabledChangedHook g_enabled_hook = nullptr;

} // namespace

void modbus_register_server_set_diag(ModbusServerDiag* d) {
    g_server_diag = d;
}

namespace panel {
void modbus_register_set_enabled_hook(ModbusEnabledChangedHook hook) {
    ::g_enabled_hook = hook;
}
} // namespace panel

namespace panel {

namespace {
constexpr uint16_t kMaxHoldingReg =
    static_cast<uint16_t>(kHoldLabelBase + (kButtonCount - 1) * kHoldLabelStride + kLabelRegCount);
constexpr uint16_t kMaxInputReg = static_cast<uint16_t>(kInClickCounterBase + kButtonCount - 1);

bool reg_in_holding_label_block(uint16_t reg, size_t& btn, uint16_t& byte_off) {
    if (reg < kHoldLabelBase) {
        return false;
    }
    const uint16_t rel = static_cast<uint16_t>(reg - kHoldLabelBase);
    btn = rel / kHoldLabelStride;
    byte_off = rel % kHoldLabelStride;
    return btn < kButtonCount;
}

} // namespace

ModbusRegisterServer::ModbusRegisterServer(ButtonModel& model) : model_(model) {}

bool ModbusRegisterServer::read_holding(uint16_t start, uint16_t qty,
                                        std::vector<uint16_t>& out) const {
    if (qty == 0 || static_cast<uint32_t>(start) + qty > kMaxHoldingReg + 1) {
        return false;
    }
    out.resize(qty);
    std::array<ButtonSnapshot, kButtonCount> snap = model_.snapshot_all();
    for (uint16_t i = 0; i < qty; ++i) {
        const uint16_t reg = static_cast<uint16_t>(start + i);
        if (reg < kHoldEnabledBase + kButtonCount) {
            const size_t b = reg - kHoldEnabledBase;
            out[i] = snap[b].enabled ? 1 : 0;
        } else if (reg < kHoldColorBase + kButtonCount) {
            const size_t b = reg - kHoldColorBase;
            out[i] = snap[b].color_index;
        } else {
            size_t btn = 0;
            uint16_t off = 0;
            if (!reg_in_holding_label_block(reg, btn, off)) {
                out[i] = 0;
                continue;
            }
            const char* lbl = snap[btn].label;
            out[i] = off < kLabelByteLen ? static_cast<uint16_t>(static_cast<uint8_t>(lbl[off])) : 0;
        }
    }
    return true;
}

bool ModbusRegisterServer::read_discrete(uint16_t start, uint16_t qty,
                                         std::vector<uint8_t>& out_coils,
                                         uint8_t& ex_code) const {
    ex_code = 0;
    if (qty == 0 || qty > 125) {
        ex_code = 0x03;
        return false;
    }
    if (start > kDiscInputMaxAddr ||
        static_cast<uint32_t>(start) + qty > static_cast<uint32_t>(kDiscInputMaxAddr) + 1) {
        ex_code = 0x02;
        return false;
    }
    const std::array<ButtonSnapshot, kButtonCount> snap = model_.snapshot_all();
    const size_t byte_count = (static_cast<size_t>(qty) + 7) / 8;
    out_coils.assign(byte_count, 0);
    for (uint16_t i = 0; i < qty; ++i) {
        const uint16_t addr = static_cast<uint16_t>(start + i);
        const size_t btn = addr - kDiscInputBase;
        const bool bit = snap[btn].pressed && snap[btn].enabled;
        if (bit) {
            out_coils[i / 8] |= static_cast<uint8_t>(1u << (i % 8));
        }
    }
    return true;
}

bool ModbusRegisterServer::read_input(uint16_t start, uint16_t qty,
                                      std::vector<uint16_t>& out) const {
    if (qty == 0 || static_cast<uint32_t>(start) + qty > kMaxInputReg + 1) {
        return false;
    }
    out.resize(qty);
    const uint32_t boot = model_.boot_id();
    std::array<ButtonSnapshot, kButtonCount> snap = model_.snapshot_all();
    for (uint16_t i = 0; i < qty; ++i) {
        const uint16_t reg = static_cast<uint16_t>(start + i);
        switch (reg) {
        case kInMapVersion:
            out[i] = kMapVersion;
            break;
        case kInBootIdHi:
            out[i] = static_cast<uint16_t>(boot >> 16);
            break;
        case kInBootIdLo:
            out[i] = static_cast<uint16_t>(boot & 0xFFFF);
            break;
        default:
            if (reg >= kInClickCounterBase && reg < kInClickCounterBase + kButtonCount) {
                out[i] = snap[reg - kInClickCounterBase].click_count;
            } else {
                out[i] = 0;
            }
            break;
        }
    }
    return true;
}

bool ModbusRegisterServer::write_holding_single(uint16_t reg, uint16_t value, uint8_t& ex_code) {
    ex_code = 0;
    if (reg < kHoldEnabledBase + kButtonCount) {
        const size_t b = reg - kHoldEnabledBase;
        bool pressed_was = false;
        model_.with_lock([&](std::array<ButtonState, kButtonCount>& st, uint32_t&) {
            pressed_was = st[b].pressed;
        });
        model_.set_enabled(b, value != 0);
        if (g_enabled_hook != nullptr) {
            g_enabled_hook(b);
        }
        const bool pressed_now = model_.snapshot(b).pressed;
        if (g_server_diag != nullptr && g_server_diag->fc06_enabled != nullptr) {
            g_server_diag->fc06_enabled(b, value, pressed_was, pressed_now);
        }
        return true;
    }
    if (reg < kHoldColorBase + kButtonCount) {
        const size_t b = reg - kHoldColorBase;
        if (value >= kPaletteCount) {
            ex_code = 0x03;
            return false;
        }
        if (!model_.set_color(b, static_cast<uint8_t>(value))) {
            ex_code = 0x03;
            return false;
        }
        return true;
    }
    ex_code = 0x02;
    return false;
}

bool ModbusRegisterServer::write_holding_multi(uint16_t start, const std::vector<uint16_t>& values,
                                               uint8_t& ex_code) {
    ex_code = 0;
    if (values.empty()) {
        return true;
    }
    size_t btn = 0;
    uint16_t off = 0;
    if (!reg_in_holding_label_block(start, btn, off)) {
        ex_code = 0x02;
        return false;
    }
    if (off != 0 || values.empty() || values.size() > kLabelRegCount) {
        ex_code = 0x03;
        return false;
    }
    const size_t write_reg_count = values.size();
    uint8_t bytes[kLabelByteLen]{};
    model_.with_lock([&](std::array<ButtonState, kButtonCount>& st, uint32_t&) {
        std::memset(bytes, 0, sizeof(bytes));
        const std::string& cur = st[btn].label;
        const size_t copy_n = cur.size() < kLabelByteLen ? cur.size() : kLabelByteLen;
        if (copy_n > 0) {
            std::memcpy(bytes, cur.data(), copy_n);
        }
    });
    uint8_t payload_low[kLabelByteLen]{};
    for (size_t i = 0; i < write_reg_count; ++i) {
        const uint8_t b = static_cast<uint8_t>(values[i] & 0xFF);
        bytes[i] = b;
        payload_low[i] = b;
    }
    const uint8_t tail_cleared_from = static_cast<uint8_t>(write_reg_count);
    if (write_reg_count < kLabelByteLen) {
        std::memset(bytes + write_reg_count, 0, kLabelByteLen - write_reg_count);
    }
    LabelApplyResult ar = LabelApplyResult::InvalidUtf8;
    bool ok = false;
    bool label_changed = false;
    model_.with_lock([&](std::array<ButtonState, kButtonCount>& st, uint32_t&) {
        const std::string before = st[btn].label;
        ar = label_apply_raw(st[btn].label, bytes);
        ok = (ar == LabelApplyResult::Ok);
        label_changed = ok && (st[btn].label != before);
    });
    if (label_changed) {
        model_.mark_ui_dirty();
    }
    if (g_server_diag != nullptr && g_server_diag->fc16_label != nullptr) {
        const uint8_t byte_count = static_cast<uint8_t>(write_reg_count * 2);
        const int utf8_rc = (ar == LabelApplyResult::Ok) ? 0 : 1;
        g_server_diag->fc16_label(btn, start, static_cast<uint16_t>(write_reg_count), byte_count,
                                  payload_low, write_reg_count, utf8_rc, ok, tail_cleared_from);
    }
    if (!ok) {
        ex_code = 0x03;
        return false;
    }
    return true;
}

ModbusProcessResult ModbusRegisterServer::process(uint8_t expected_slave, const ModbusRequest& req,
                                                  std::vector<uint8_t>& out_response,
                                                  uint8_t& exception_code) {
    if (req.slave == 0 || req.slave != expected_slave) {
        return ModbusProcessResult::NotForUs;
    }
    exception_code = 0;
    if (req.function == 0x02) {
        std::vector<uint8_t> bits;
        if (!read_discrete(req.start_reg, req.quantity, bits, exception_code)) {
            out_response = modbus_encode_exception(req.slave, req.function, exception_code);
            return ModbusProcessResult::Exception;
        }
        uint8_t mask6 = 0;
        {
            const std::array<ButtonSnapshot, kButtonCount> snap = model_.snapshot_all();
            for (size_t i = 0; i < kButtonCount; ++i) {
                if (snap[i].pressed && snap[i].enabled) {
                    mask6 |= static_cast<uint8_t>(1u << i);
                }
            }
        }
        const uint8_t resp0 = bits.empty() ? 0 : bits[0];
        if (g_server_diag != nullptr && g_server_diag->fc02_read != nullptr) {
            g_server_diag->fc02_read(req.start_reg, req.quantity, mask6, resp0);
        }
        out_response = modbus_encode_discrete_read_response(req.slave, bits.data(), bits.size());
        return ModbusProcessResult::Handled;
    }
    if (req.function == 0x03) {
        std::vector<uint16_t> values;
        if (!read_holding(req.start_reg, req.quantity, values)) {
            out_response = modbus_encode_exception(req.slave, req.function, 0x02);
            return ModbusProcessResult::Exception;
        }
        out_response =
            modbus_encode_read_response(req.slave, req.function, values.data(), values.size());
        return ModbusProcessResult::Handled;
    }
    if (req.function == 0x04) {
        std::vector<uint16_t> values;
        if (!read_input(req.start_reg, req.quantity, values)) {
            out_response = modbus_encode_exception(req.slave, req.function, 0x02);
            return ModbusProcessResult::Exception;
        }
        out_response =
            modbus_encode_read_response(req.slave, req.function, values.data(), values.size());
        return ModbusProcessResult::Handled;
    }
    if (req.function == 0x06) {
        if (!write_holding_single(req.start_reg, req.write_single_value, exception_code)) {
            out_response = modbus_encode_exception(req.slave, req.function, exception_code);
            return ModbusProcessResult::Exception;
        }
        ModbusResponse echo{};
        echo.slave = req.slave;
        echo.function = 0x06;
        echo.pdu_tail = {static_cast<uint8_t>(req.start_reg >> 8),
                         static_cast<uint8_t>(req.start_reg & 0xFF),
                         static_cast<uint8_t>(req.write_single_value >> 8),
                         static_cast<uint8_t>(req.write_single_value & 0xFF)};
        out_response = modbus_build_response(echo);
        return ModbusProcessResult::Handled;
    }
    if (req.function == 0x10) {
        if (!write_holding_multi(req.start_reg, req.write_values, exception_code)) {
            out_response = modbus_encode_exception(req.slave, req.function, exception_code);
            return ModbusProcessResult::Exception;
        }
        ModbusResponse ack{};
        ack.slave = req.slave;
        ack.function = 0x10;
        ack.pdu_tail = {static_cast<uint8_t>(req.start_reg >> 8),
                        static_cast<uint8_t>(req.start_reg & 0xFF),
                        static_cast<uint8_t>(req.quantity >> 8),
                        static_cast<uint8_t>(req.quantity & 0xFF)};
        out_response = modbus_build_response(ack);
        return ModbusProcessResult::Handled;
    }
    out_response = modbus_encode_exception(req.slave, req.function, 0x01);
    return ModbusProcessResult::Exception;
}

} // namespace panel