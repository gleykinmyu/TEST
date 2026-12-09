#include "esp_stub/esp_mb_test.h"

#include "mb/esp_mb_glue.h"
#include "mb/register_access.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

void reset_stub() {
    esp_stub_set_broadcast(false);
    esp_stub_reset_counters();
}

int test_address_mapping() {
    reset_stub();
    uint16_t mem = 0xABCD;
    panel::RegisterAccess ra;
    panel::AreaSpec spec{panel::AreaType::Holding, 0, 1, &mem, nullptr, nullptr};
    assert(ra.add_areas(&spec, 1));
    panel::esp_mb_bind(&ra);

    uint8_t buf[3]{0x12, 0x34, 0xFF};
    assert(mbc_reg_holding_slave_cb(nullptr, buf + 1, 1, 1, MB_REG_READ) == MB_ENOERR);
    assert(buf[1] == 0xAB && buf[2] == 0xCD);

    uint16_t hi = 65535;
    panel::AreaSpec hi_spec{panel::AreaType::Holding, 65535, 1, &hi, nullptr, nullptr};
    panel::RegisterAccess ra_hi;
    assert(ra_hi.add_areas(&hi_spec, 1));
    panel::esp_mb_bind(&ra_hi);
    uint8_t one[2]{};
    assert(mbc_reg_holding_slave_cb(nullptr, one, 0, 1, MB_REG_READ) == MB_ENOERR);
    assert(mbc_reg_holding_slave_cb(nullptr, one, 0, 2, MB_REG_READ) == MB_ENOREG);
    return 0;
}

int test_be_unaligned_and_125() {
    reset_stub();
    std::vector<uint16_t> mem(125, 0);
    panel::RegisterAccess ra;
    panel::AreaSpec spec{panel::AreaType::Holding, 10, 125, mem.data(), nullptr, nullptr};
    assert(ra.add_areas(&spec, 1));
    panel::esp_mb_bind(&ra);
    for (size_t i = 0; i < 125; ++i) {
        mem[i] = static_cast<uint16_t>(1000 + i);
    }
    std::vector<uint8_t> blob(1 + 125 * 2);
    assert(mbc_reg_holding_slave_cb(nullptr, blob.data() + 1, 11, 125, MB_REG_READ) == MB_ENOERR);
    for (size_t i = 0; i < 125; ++i) {
        const size_t o = 1 + i * 2;
        const uint16_t v = static_cast<uint16_t>((blob[o] << 8) | blob[o + 1]);
        assert(v == mem[i]);
    }
    return 0;
}

int test_broadcast_and_missing() {
    reset_stub();
    uint16_t mem = 1;
    panel::RegisterAccess ra;
    panel::AreaSpec spec{panel::AreaType::Holding, 5, 1, &mem, nullptr, nullptr};
    assert(ra.add_areas(&spec, 1));
    panel::esp_mb_bind(&ra);

    esp_stub_set_broadcast(true);
    uint8_t w[2]{0xFF, 0xFF};
    assert(mbc_reg_holding_slave_cb(nullptr, w, 6, 1, MB_REG_WRITE) == MB_ENOERR);
    assert(mem == 1);
    assert(esp_stub_ok_count() == 0 && esp_stub_err_count() == 0);

    esp_stub_set_broadcast(false);
    assert(mbc_reg_holding_slave_cb(nullptr, w, 99, 1, MB_REG_WRITE) == MB_ENOREG);
    assert(esp_stub_err_count() == 1);
    return 0;
}

int test_coils_fc05_and_bits() {
    reset_stub();
    uint8_t mem[2]{};
    panel::RegisterAccess ra;
    panel::AreaSpec spec{panel::AreaType::Coils, 0, 16, mem, nullptr, nullptr};
    assert(ra.add_areas(&spec, 1));
    panel::esp_mb_bind(&ra);

    uint8_t fc05[1]{1};
    assert(mbc_reg_coils_slave_cb(nullptr, fc05, 1, 1, MB_REG_WRITE) == MB_ENOERR);
    assert((mem[0] & 1u) != 0);

    uint8_t packed[1]{0x7F};
    assert(mbc_reg_coils_slave_cb(nullptr, packed, 1, 7, MB_REG_WRITE) == MB_ENOERR);
    assert(mbc_reg_coils_slave_cb(nullptr, packed, 1, 8, MB_REG_WRITE) == MB_ENOERR);
    return 0;
}

int test_discrete_garbage() {
    reset_stub();
    uint8_t mem2[1]{0x05};
    panel::RegisterAccess ra;
    panel::AreaSpec d2{panel::AreaType::Discrete, 300, 6, mem2, nullptr, nullptr};
    assert(ra.add_areas(&d2, 1));
    panel::esp_mb_bind(&ra);
    uint8_t out[3]{0x11, 0x22, 0x33};
    assert(mbc_reg_discrete_slave_cb(nullptr, out, 301, 6) == MB_ENOERR);
    assert(out[1] == 0x22);
    return 0;
}

int test_addr_65535_bits() {
    reset_stub();
    uint8_t coil_mem[1]{0};
    uint8_t disc_mem[1]{0x01};
    panel::RegisterAccess ra;
    panel::AreaSpec c{panel::AreaType::Coils, 65535, 1, coil_mem, nullptr, nullptr};
    panel::AreaSpec d{panel::AreaType::Discrete, 65535, 1, disc_mem, nullptr, nullptr};
    assert(ra.add_areas(&c, 1));
    assert(ra.add_areas(&d, 1));
    panel::esp_mb_bind(&ra);
    uint8_t cw[1]{1};
    assert(mbc_reg_coils_slave_cb(nullptr, cw, 0, 1, MB_REG_WRITE) == MB_ENOERR);
    uint8_t dr[1]{};
    assert(mbc_reg_discrete_slave_cb(nullptr, dr, 0, 1) == MB_ENOERR);
    assert((dr[0] & 1u) != 0);
    return 0;
}

} // namespace

int run_esp_mb_callbacks_tests() {
    assert(test_address_mapping() == 0);
    assert(test_be_unaligned_and_125() == 0);
    assert(test_broadcast_and_missing() == 0);
    assert(test_coils_fc05_and_bits() == 0);
    assert(test_discrete_garbage() == 0);
    assert(test_addr_65535_bits() == 0);
    return 0;
}