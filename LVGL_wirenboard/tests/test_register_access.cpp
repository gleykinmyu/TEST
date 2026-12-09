#include "mb/bank.h"
#include "mb/bits.h"
#include "mb/esp_pdu_check.h"
#include "mb/reg_lock.h"
#include "mb/register_access.h"
#include "mb_registrar.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>

namespace {

struct RegA : panel::RegisterField<2> {};
struct BlkB : panel::BlockField<2> {};
struct InpC : panel::RegisterField<1> {};
struct DiscD : panel::BitField {};
struct DiscE : panel::BitField {};
struct CoilF : panel::BitField {};
struct CoilG : panel::BitField {};

using AccessBank =
    panel::Bank<3, panel::Holding<RegA, BlkB>, panel::Input<InpC>, panel::Discrete<DiscD, DiscE>,
                panel::Coils<CoilF, CoilG>>;

using HoldingOnlyBank =
    panel::Bank<3, panel::Holding<RegA, BlkB>, panel::Input<>, panel::Discrete<>, panel::Coils<>>;

std::atomic<unsigned> g_hook_count{0};

void hook_cb(void* /*ctx*/) {
    g_hook_count.fetch_add(1, std::memory_order_relaxed);
}

bool load_bank(panel::RegisterAccess& ra, AccessBank& bank, uint16_t h_base = 100,
                 uint16_t i_base = 200, uint16_t d_base = 300, uint16_t c_base = 400) {
    panel::TestRegistrar reg;
    reg.reset();
    if (!bank.register_mb(reg, h_base, i_base, d_base, c_base)) {
        return false;
    }
    for (const panel::AreaSpec& s : reg.all_specs()) {
        panel::AreaSpec copy = s;
        if (!ra.add_areas(&copy, 1)) {
            return false;
        }
    }
    return true;
}

int test_holding_rw() {
    AccessBank bank;
    panel::RegisterAccess ra;
    assert(load_bank(ra, bank));
    uint16_t w[] = {1, 2, 3, 4, 5, 6, 7, 8};
    assert(ra.holding(100, AccessBank::kHoldingRegs, w, panel::Access::Write) ==
           panel::Result::Ok);
    uint16_t r[8]{};
    assert(ra.holding(100, AccessBank::kHoldingRegs, r, panel::Access::Read) ==
           panel::Result::Ok);
    assert(std::memcmp(w, r, AccessBank::kHoldingRegs * sizeof(uint16_t)) == 0);
    return 0;
}

int test_input_read_only() {
    AccessBank bank;
    {
        panel::RegGuard g;
        bank.set<InpC>(0, 11);
        bank.set<InpC>(1, 22);
    }
    panel::RegisterAccess ra;
    assert(load_bank(ra, bank));
    uint16_t r[3]{};
    assert(ra.input(200, 3, r) == panel::Result::Ok);
    assert(r[0] == 11 && r[1] == 22);
    uint16_t bad = 99;
    assert(ra.holding(200, 1, &bad, panel::Access::Write) == panel::Result::IllegalAddress);
    return 0;
}

int test_discrete_and_coils() {
    AccessBank bank;
    {
        panel::RegGuard g;
        bank.set<DiscD>(0, true);
        bank.set<CoilF>(1, true);
    }
    panel::RegisterAccess ra;
    assert(load_bank(ra, bank));
    uint8_t d[2];
    std::memset(d, 0xFF, sizeof(d));
    d[1] = 0x5A;
    assert(ra.discrete(300, 6, d) == panel::Result::Ok);
    assert((d[0] & 1u) != 0);
    assert(d[1] == 0x5A);
    assert((d[0] & 0xFEu) == 0);
    uint8_t c[1]{0};
    assert(ra.coils(400, 6, c, panel::Access::Read) == panel::Result::Ok);
    assert((c[0] & 2u) != 0);
    c[0] = 0xFF;
    assert(ra.coils(400, 2, c, panel::Access::Write) == panel::Result::Ok);
    {
        panel::RegGuard g;
        assert(bank.get<CoilF>(0) == true);
        assert(bank.get<CoilF>(1) == true);
    }
    return 0;
}

int test_gaps_and_boundaries() {
    AccessBank b1;
    HoldingOnlyBank b2;
    panel::RegisterAccess ra;
    panel::TestRegistrar r1;
    r1.reset();
    assert(b1.register_mb(r1, 0, 50, 100, 150));
    panel::TestRegistrar r2;
    r2.reset();
    assert(b2.register_mb(r2, 20));
    for (const panel::AreaSpec& s : r1.all_specs()) {
        panel::AreaSpec c = s;
        assert(ra.add_areas(&c, 1));
    }
    for (const panel::AreaSpec& s : r2.all_specs()) {
        panel::AreaSpec c = s;
        assert(ra.add_areas(&c, 1));
    }
    uint16_t v = 1;
    uint16_t trio[3] = {1, 2, 3};
    assert(ra.holding(19, 1, &v, panel::Access::Write) == panel::Result::IllegalAddress);
    assert(ra.holding(10, 15, &v, panel::Access::Write) == panel::Result::IllegalAddress);
    assert(ra.holding(5, 3, trio, panel::Access::Write) == panel::Result::Ok);
    return 0;
}

int test_addr_limit() {
    uint16_t mem[1]{123};
    panel::RegisterAccess ra;
    panel::AreaSpec spec{panel::AreaType::Holding, 65535, 1, mem, nullptr, nullptr};
    assert(ra.add_areas(&spec, 1));
    uint16_t one = 0;
    uint16_t two[2]{};
    assert(ra.holding(65535, 1, &one, panel::Access::Read) == panel::Result::Ok);
    assert(one == 123);
    assert(ra.holding(65535, 2, two, panel::Access::Read) == panel::Result::IllegalAddress);
    assert(ra.holding(0, 1, &one, panel::Access::Read) == panel::Result::IllegalAddress);

    uint8_t coil[1]{};
    uint8_t disc[1]{0x01};
    panel::AreaSpec cs{panel::AreaType::Coils, 65535, 1, coil, nullptr, nullptr};
    panel::AreaSpec ds{panel::AreaType::Discrete, 65535, 1, disc, nullptr, nullptr};
    assert(ra.add_areas(&cs, 1));
    assert(ra.add_areas(&ds, 1));
    uint8_t cw[1]{1};
    assert(ra.coils(65535, 1, cw, panel::Access::Write) == panel::Result::Ok);
    uint8_t dr[1]{};
    assert(ra.discrete(65535, 1, dr) == panel::Result::Ok);
    assert((dr[0] & 1u) != 0);
    return 0;
}

int test_dirty_and_hook() {
    AccessBank bank;
    panel::RegisterAccess ra;
    assert(load_bank(ra, bank));
    ra.set_write_hook(hook_cb, nullptr);
    g_hook_count.store(0);
    bank.dirty().take([](size_t) {});
    uint16_t w[] = {9, 10};
    assert(ra.holding(100, 2, w, panel::Access::Write) == panel::Result::Ok);
    assert(g_hook_count.load() == 1);
    std::vector<size_t> touched;
    bank.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 1 && touched[0] == 0);

    bank.dirty().take([](size_t) {});
    assert(ra.holding(100, 2, w, panel::Access::Write) == panel::Result::Ok);
    assert(g_hook_count.load() == 2);

    bank.dirty().take([](size_t) {});
    w[0] = 1;
    assert(ra.holding(106, 1, w, panel::Access::Write) == panel::Result::Ok);
    touched.clear();
    bank.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 3);

    bank.dirty().take([](size_t) {});
    uint8_t cb = 0x1;
    assert(ra.coils(401, 1, &cb, panel::Access::Write) == panel::Result::Ok);
    touched.clear();
    bank.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 1 && touched[0] == 1);

    g_hook_count.store(0);
    assert(ra.holding(100, 1, w, panel::Access::Read) == panel::Result::Ok);
    assert(g_hook_count.load() == 0);
    return 0;
}

int test_failed_write_unchanged() {
    AccessBank bank;
    panel::RegisterAccess ra;
    assert(load_bank(ra, bank));
    ra.set_write_hook(hook_cb, nullptr);
    {
        panel::RegGuard g;
        bank.set<RegA>(0, std::array<uint16_t, 2>{1, 2});
    }
    bank.dirty().take([](size_t) {});
    g_hook_count.store(0);
    uint16_t blob[10]{};
    blob[0] = 99;
    assert(ra.holding(100, 10, blob, panel::Access::Write) == panel::Result::IllegalAddress);
    assert(g_hook_count.load() == 0);
    {
        panel::RegGuard g;
        auto v = bank.get<RegA>(0);
        assert(v[0] == 1 && v[1] == 2);
    }
    assert(!bank.dirty().any());
    return 0;
}

int test_bits_exhaustive() {
    constexpr uint16_t kBits = 32;
    uint8_t storage[panel::bit_storage_bytes(kBits) + 2];
    std::memset(storage, 0, sizeof(storage));
    storage[0] = 0xA5;
    storage[sizeof(storage) - 1] = 0xA5;
    uint8_t* mem = storage + 1;
    bool model[kBits]{};
    panel::RegisterAccess ra;
    panel::AreaSpec spec{panel::AreaType::Coils, 0, kBits, mem, nullptr, nullptr};
    assert(ra.add_areas(&spec, 1));

    for (uint16_t rel = 0; rel < kBits; ++rel) {
        for (uint16_t count = 1; count <= kBits - rel; ++count) {
            uint8_t buf[8];
            std::memset(buf, 0xCC, sizeof(buf));
            for (uint16_t k = 0; k < count; ++k) {
                if (model[rel + k]) {
                    buf[k / 8] |= static_cast<uint8_t>(1u << (k % 8));
                }
            }
            assert(ra.coils(rel, count, buf, panel::Access::Write) == panel::Result::Ok);
            for (uint16_t k = 0; k < count; ++k) {
                model[rel + k] = (buf[k / 8] & static_cast<uint8_t>(1u << (k % 8))) != 0;
            }
            std::memset(buf, 0xDD, sizeof(buf));
            assert(ra.coils(rel, count, buf, panel::Access::Read) == panel::Result::Ok);
            if (count % 8 != 0) {
                const uint8_t mask = static_cast<uint8_t>((1u << (count % 8)) - 1u);
                assert((buf[(count - 1) / 8] & static_cast<uint8_t>(~mask)) == 0);
            }
            for (uint16_t k = 0; k < count; ++k) {
                const bool got = (buf[k / 8] & static_cast<uint8_t>(1u << (k % 8))) != 0;
                assert(got == model[rel + k]);
            }
            const size_t used = (count + 7) / 8;
            for (size_t b = used; b < sizeof(buf); ++b) {
                assert(buf[b] == 0xDD);
            }
        }
    }
    assert(storage[0] == 0xA5 && storage[sizeof(storage) - 1] == 0xA5);
    return 0;
}

int test_bit_neighbor_and_sizes() {
    uint8_t storage[3 + 2];
    storage[0] = 0xA5;
    storage[4] = 0xA5;
    uint8_t* mem = storage + 1;
    mem[0] = 0xFF;
    mem[1] = 0xFF;
    panel::RegisterAccess ra;
    panel::AreaSpec a5{panel::AreaType::Discrete, 0, 5, mem, nullptr, nullptr};
    assert(ra.add_areas(&a5, 1));
    uint8_t out[1]{0};
    assert(ra.discrete(5, 1, out) == panel::Result::IllegalAddress);
    panel::AreaSpec a6{panel::AreaType::Discrete, 6, 5, mem, nullptr, nullptr};
    assert(ra.add_areas(&a6, 1));
    assert(ra.discrete(3, 1, out) == panel::Result::Ok);
    assert(mem[0] == 0xFF);
    uint8_t w = 0;
    assert(ra.coils(0, 1, &w, panel::Access::Write) == panel::Result::IllegalAddress);
    assert(storage[0] == 0xA5 && storage[4] == 0xA5);
    return 0;
}

int test_freeze_and_coils_reg() {
    panel::RegisterAccess ra;
    uint16_t mem[1]{};
    panel::AreaSpec s{panel::AreaType::Holding, 0, 1, mem, nullptr, nullptr};
    assert(ra.add_areas(&s, 1));
    ra.freeze();
    assert(ra.frozen());
    assert(!ra.add_areas(&s, 1));

    HoldingOnlyBank bank;
    panel::TestRegistrar reg;
    reg.reset();
    assert(!bank.register_mb(reg, 0, panel::Bank<3, panel::Holding<RegA, BlkB>, panel::Input<>,
                                                  panel::Discrete<>, panel::Coils<>>::kNoAddr,
                               panel::Bank<3, panel::Holding<RegA, BlkB>, panel::Input<>,
                                           panel::Discrete<>, panel::Coils<>>::kNoAddr,
                               100));
    return 0;
}

int test_set_and_mark() {
    AccessBank bank;
    bank.dirty().take([](size_t) {});
    {
        panel::RegGuard g;
        bank.set_and_mark<RegA>(1, std::array<uint16_t, 2>{7, 8});
    }
    size_t n = 0;
    bank.dirty().take([&](size_t i) {
        assert(i == 1);
        ++n;
    });
    assert(n == 1);

    bank.dirty().take([](size_t) {});
    {
        panel::RegGuard g;
        bank.set_and_mark<BlkB>(0, uint16_t{42});
    }
    n = 0;
    bank.dirty().take([&](size_t) { ++n; });
    assert(n == 3);

    bank.dirty().take([](size_t) {});
    {
        panel::RegGuard g;
        bank.set_and_mark<CoilF>(2, true);
    }
    n = 0;
    bank.dirty().take([&](size_t i) {
        assert(i == 2);
        ++n;
    });
    assert(n == 1);
    return 0;
}

int test_null_data_and_pdu() {
    panel::RegisterAccess ra;
    uint16_t mem[1]{};
    panel::AreaSpec s{panel::AreaType::Holding, 0, 1, mem, nullptr, nullptr};
    assert(ra.add_areas(&s, 1));
    assert(ra.holding(0, 1, nullptr, panel::Access::Read) == panel::Result::DeviceFailure);

    uint8_t pdu16[6 + 248]{};
    pdu16[0] = 0x10;
    assert(panel::esp_check_fc16_pdu(pdu16, 5) == 0x03);
    pdu16[4] = 0;
    assert(panel::esp_check_fc16_pdu(pdu16, 6) == 0x03);
    pdu16[4] = 1;
    pdu16[5] = 2;
    assert(panel::esp_check_fc16_pdu(pdu16, 8) == 0);
    assert(panel::esp_check_fc16_pdu(pdu16, 7) == 0x03);
    assert(panel::esp_check_fc16_pdu(pdu16, 9) == 0x03);
    pdu16[3] = 0;
    pdu16[4] = 123;
    pdu16[5] = static_cast<uint8_t>(123 * 2);
    assert(panel::esp_check_fc16_pdu(pdu16, static_cast<uint16_t>(6 + pdu16[5])) == 0);
    pdu16[4] = 124;
    pdu16[5] = static_cast<uint8_t>(124 * 2);
    assert(panel::esp_check_fc16_pdu(pdu16, static_cast<uint16_t>(6 + pdu16[5])) == 0x03);

    const unsigned bc_max = (0x07B0u + 7u) / 8u;
    std::vector<uint8_t> pdu15(6 + bc_max);
    pdu15[0] = 0x0F;
    pdu15[3] = 0x07;
    pdu15[4] = 0xB0;
    pdu15[5] = static_cast<uint8_t>(bc_max);
    assert(panel::esp_check_fc15_pdu(pdu15.data(), static_cast<uint16_t>(pdu15.size())) == 0);
    pdu15[4] = 0xB1;
    assert(panel::esp_check_fc15_pdu(pdu15.data(), static_cast<uint16_t>(pdu15.size())) == 0x03);
    pdu15[3] = 0;
    pdu15[4] = 0;
    pdu15[5] = 0;
    assert(panel::esp_check_fc15_pdu(pdu15.data(), 6) == 0x03);
    pdu15[4] = 8;
    pdu15[5] = 1;
    assert(panel::esp_check_fc15_pdu(pdu15.data(), 7) == 0);
    pdu15[4] = 8;
    assert(panel::esp_check_fc15_pdu(pdu15.data(), 8) == 0x03);
    assert(panel::esp_check_fc15_pdu(pdu15.data(), 6) == 0x03);
    return 0;
}

int test_concurrency() {
    AccessBank bank;
    panel::RegisterAccess ra;
    assert(load_bank(ra, bank));
    ra.set_write_hook(hook_cb, nullptr);
    g_hook_count.store(0);
    bank.dirty().take([](size_t) {});

    constexpr int kWrites = 4000;
    constexpr int kReads = 8000;

    std::thread master([&] {
        for (int i = 0; i < kWrites; ++i) {
            const uint16_t v = static_cast<uint16_t>(i);
            uint16_t pair[2] = {v, static_cast<uint16_t>(v + 1)};
            assert(ra.holding(100, 2, pair, panel::Access::Write) == panel::Result::Ok);
            uint8_t coil = static_cast<uint8_t>((i & 1u) ? 0x07 : 0x00);
            assert(ra.coils(400, 3, &coil, panel::Access::Write) == panel::Result::Ok);
        }
    });

    std::thread reader([&] {
        for (int i = 0; i < kReads; ++i) {
            panel::RegGuard g;
            auto regs = bank.get<RegA>(0);
            assert(regs[1] == static_cast<uint16_t>(regs[0] + 1));
            const bool c0 = bank.get<CoilF>(0);
            const bool c1 = bank.get<CoilF>(1);
            const bool c2 = bank.get<CoilF>(2);
            assert(c0 == c1 && c1 == c2);
        }
        uint16_t rd[2]{};
        assert(ra.holding(100, 2, rd, panel::Access::Read) == panel::Result::Ok);
        assert(rd[1] == static_cast<uint16_t>(rd[0] + 1));
        uint8_t cb[1]{};
        assert(ra.coils(400, 3, cb, panel::Access::Read) == panel::Result::Ok);
        const bool all_on = (cb[0] & 0x07u) == 0x07u;
        const bool all_off = (cb[0] & 0x07u) == 0;
        assert(all_on || all_off);
    });

    master.join();
    reader.join();

    assert(g_hook_count.load() == static_cast<unsigned>(kWrites * 2));
    bank.dirty().take([&](size_t) {});
    uint16_t tail[2]{};
    assert(ra.holding(100, 2, tail, panel::Access::Read) == panel::Result::Ok);
    assert(tail[0] == static_cast<uint16_t>(kWrites - 1));
    return 0;
}

} // namespace

int run_register_access_tests() {
    assert(test_holding_rw() == 0);
    assert(test_input_read_only() == 0);
    assert(test_discrete_and_coils() == 0);
    assert(test_gaps_and_boundaries() == 0);
    assert(test_addr_limit() == 0);
    assert(test_dirty_and_hook() == 0);
    assert(test_failed_write_unchanged() == 0);
    assert(test_bits_exhaustive() == 0);
    assert(test_bit_neighbor_and_sizes() == 0);
    assert(test_freeze_and_coils_reg() == 0);
    assert(test_set_and_mark() == 0);
    assert(test_null_data_and_pdu() == 0);
    assert(test_concurrency() == 0);
    return 0;
}