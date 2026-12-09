#include "mb/esp_mb_glue.h"
#include "mb/register_access.h"

// Must not include esp_modbus_slave.h / mbcontroller.h — weak attribute on declarations.
#ifdef MB_SLAVE_GET_IFACE
#error "esp_mb_callbacks.cpp must not include esp_modbus_slave.h (callbacks would be weak)."
#endif

#include "mb_types.h"

typedef struct mb_base_t mb_base_t;

namespace {

panel::RegisterAccess* g_access = nullptr;

constexpr uint16_t kMaxRegXfer = 125;

uint16_t be_to_u16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

void u16_to_be(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v >> 8);
    p[1] = static_cast<uint8_t>(v & 0xFFu);
}

mb_err_enum_t map_result(panel::Result r) {
    switch (r) {
    case panel::Result::Ok:
        return MB_ENOERR;
    case panel::Result::IllegalAddress:
        return MB_ENOREG;
    case panel::Result::IllegalValue:
        return MB_EINVAL; // ESP-Modbus maps most non-ENOERR codes to exception 04.
    case panel::Result::DeviceFailure:
        return MB_EIO;
    }
    return MB_EIO;
}

panel::Access map_mode(mb_reg_mode_enum_t mode) {
    return (mode == MB_REG_WRITE) ? panel::Access::Write : panel::Access::Read;
}

mb_err_enum_t finish(bool ok, mb_err_enum_t err) {
    panel::esp_mb_note_result(ok);
    return err;
}

template<typename Fn>
mb_err_enum_t with_access(Fn fn) {
    if (!panel::esp_mb_begin_request()) {
        return MB_ENOERR;
    }
    if (g_access == nullptr) {
        return finish(false, MB_EIO);
    }
    const panel::Result r = fn(*g_access);
    const mb_err_enum_t err = map_result(r);
    return finish(err == MB_ENOERR, err);
}

} // namespace

namespace panel {

void esp_mb_bind(RegisterAccess* access) {
    g_access = access;
}

} // namespace panel

extern "C" {

mb_err_enum_t mbc_reg_holding_slave_cb(mb_base_t* inst, uint8_t* reg_buffer, uint16_t address,
                                       uint16_t n_regs, mb_reg_mode_enum_t mode) {
    (void)inst;
    if (reg_buffer == nullptr) {
        return MB_EINVAL;
    }
    if (n_regs > kMaxRegXfer) {
        if (!panel::esp_mb_begin_request()) {
            return MB_ENOERR;
        }
        return finish(false, MB_EINVAL);
    }
    const uint16_t addr = static_cast<uint16_t>(address - 1);
    const panel::Access acc = map_mode(mode);
    uint16_t tmp[kMaxRegXfer];
    if (acc == panel::Access::Write) {
        for (uint16_t i = 0; i < n_regs; ++i) {
            tmp[i] = be_to_u16(reg_buffer + (static_cast<size_t>(i) * 2));
        }
    }
    return with_access([&](panel::RegisterAccess& access) {
        const panel::Result r = access.holding(addr, n_regs, tmp, acc);
        if (r == panel::Result::Ok && acc == panel::Access::Read) {
            for (uint16_t i = 0; i < n_regs; ++i) {
                u16_to_be(reg_buffer + (static_cast<size_t>(i) * 2), tmp[i]);
            }
        }
        return r;
    });
}

mb_err_enum_t mbc_reg_input_slave_cb(mb_base_t* inst, uint8_t* reg_buffer, uint16_t address,
                                     uint16_t n_regs) {
    (void)inst;
    if (reg_buffer == nullptr) {
        return MB_EINVAL;
    }
    if (n_regs > kMaxRegXfer) {
        if (!panel::esp_mb_begin_request()) {
            return MB_ENOERR;
        }
        return finish(false, MB_EINVAL);
    }
    const uint16_t addr = static_cast<uint16_t>(address - 1);
    uint16_t tmp[kMaxRegXfer];
    return with_access([&](panel::RegisterAccess& access) {
        const panel::Result r = access.input(addr, n_regs, tmp);
        if (r == panel::Result::Ok) {
            for (uint16_t i = 0; i < n_regs; ++i) {
                u16_to_be(reg_buffer + (static_cast<size_t>(i) * 2), tmp[i]);
            }
        }
        return r;
    });
}

mb_err_enum_t mbc_reg_discrete_slave_cb(mb_base_t* inst, uint8_t* reg_buffer, uint16_t address,
                                        uint16_t n_discrete) {
    (void)inst;
    if (reg_buffer == nullptr) {
        return MB_EINVAL;
    }
    const uint16_t addr = static_cast<uint16_t>(address - 1);
    return with_access([&](panel::RegisterAccess& access) {
        return access.discrete(addr, n_discrete, reg_buffer);
    });
}

mb_err_enum_t mbc_reg_coils_slave_cb(mb_base_t* inst, uint8_t* reg_buffer, uint16_t address,
                                     uint16_t n_coils, mb_reg_mode_enum_t mode) {
    (void)inst;
    if (reg_buffer == nullptr) {
        return MB_EINVAL;
    }
    const uint16_t addr = static_cast<uint16_t>(address - 1);
    const panel::Access acc = map_mode(mode);
    return with_access([&](panel::RegisterAccess& access) {
        return access.coils(addr, n_coils, reg_buffer, acc);
    });
}

} // extern "C"