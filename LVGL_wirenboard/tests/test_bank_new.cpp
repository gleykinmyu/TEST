#include "mb/bank.h"
#include "mb/mb_areas.h"
#include "mb/register_access.h"
#include "ui/palette.h"
#include "mb/reg_lock.h"
#include "mb_registrar.h"
#include "test_model.h"
#include "ui/button/button_bank.h"
#include "ui/props.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <vector>

namespace {

struct State : panel::RegisterField<1> {};
struct Minimum : panel::RegisterField<1> {};
struct Maximum : panel::RegisterField<1> {};
struct Value : panel::RegisterField<1> {};

template<size_t N>
using LabelBank =
    panel::Bank<N, panel::Holding<panel::Color, panel::Text>, panel::Input<>, panel::Discrete<>>;

template<size_t N>
using LedBank =
    panel::Bank<N, panel::Holding<panel::Color, State>, panel::Input<>, panel::Discrete<>>;

template<size_t N>
using SliderBank =
    panel::Bank<N, panel::Holding<panel::Enabled, Minimum, Maximum, Value>, panel::Input<>,
                panel::Discrete<>>;

int test_layout() {
    static_assert(panel::ButtonBank<4>::kHoldingRegs == 136);
    static_assert(panel::ButtonBank<4>::offset<panel::Enabled>() == 0);
    static_assert(panel::ButtonBank<4>::offset<panel::Color>() == 4);
    static_assert(panel::ButtonBank<4>::offset<panel::Text>() == 8);
    static_assert(panel::ButtonBank<4>::kInputRegs == 4);
    static_assert(panel::ButtonBank<4>::kDiscreteBits == 4);

    static_assert(panel::ButtonBank<panel::kButtonCount>::kHoldingRegs == 204);
    static_assert(panel::ButtonBank<panel::kButtonCount>::offset<panel::Enabled>() == 0);
    static_assert(panel::ButtonBank<panel::kButtonCount>::offset<panel::Color>() == 6);
    static_assert(panel::ButtonBank<panel::kButtonCount>::offset<panel::Text>() == 12);
    static_assert(panel::ButtonBank<panel::kButtonCount>::offset<panel::ClickCounter>() == 0);
    static_assert(panel::ButtonBank<panel::kButtonCount>::kInputRegs == 6);

    static_assert(LabelBank<2>::kHoldingRegs == 66);
    static_assert(LedBank<4>::kHoldingRegs == 8);
    static_assert(SliderBank<3>::offset<Minimum>() == 3);
    static_assert(SliderBank<3>::offset<Maximum>() == 6);
    static_assert(SliderBank<3>::offset<Value>() == 9);
    return 0;
}

int test_initial_dirty() {
    panel::ButtonBank<4> bank;
    assert(bank.dirty().any());
    size_t marked = 0;
    bank.dirty().take([&](size_t) { ++marked; });
    assert(marked == 4);
    assert(!bank.dirty().any());
    return 0;
}

int test_storage_sizes() {
    static_assert(panel::ButtonBank<4>::kDiscreteStorage == panel::bit_storage_bytes(4));
    static_assert(LabelBank<2>::kDiscreteStorage == 0);
    return 0;
}

int test_get_set() {
    panel::ButtonBank<2> bank;
    {
        panel::RegGuard guard;
        bank.set<panel::Enabled>(0, 1);
        bank.set<panel::Enabled>(1, 0);
        bank.set<panel::Color>(1, 5);
        std::array<uint16_t, 32> text{};
        text[0] = static_cast<uint16_t>('A');
        bank.set<panel::Text>(0, text);
        bank.set<panel::ClickCounter>(0, 42);
        bank.set<panel::Pressed>(1, true);

        assert(bank.get<panel::Enabled>(0) == 1);
        assert(bank.get<panel::Color>(1) == 5);
        assert(bank.get<panel::Text>(0)[0] == static_cast<uint16_t>('A'));
        assert(bank.get<panel::ClickCounter>(0) == 42);
        assert(bank.get<panel::Pressed>(1) == true);
    }
    assert(panel::reg_lock_depth_for_test() == 0);
    return 0;
}

int test_register_mb_and_no_addr() {
    panel::TestRegistrar reg;
    reg.reset();
    SliderBank<2> slider;
    assert(slider.register_mb(reg, 100, 0xFFFF, 0xFFFF));
    assert(reg.all_specs().size() == 1);

    reg.reset();
    assert(!slider.register_mb(reg, SliderBank<2>::kNoAddr, 0xFFFF, 0xFFFF));
    assert(!slider.register_mb(reg, 100, 200, 0xFFFF));
    assert(reg.all_specs().empty());

    panel::ButtonBank<2> btn;
    reg.reset();
    assert(btn.register_mb(reg, 0, 1000, 2000));
    assert(reg.all_specs().size() == 3);
    return 0;
}

void route_write(panel::TestRegistrar& reg, uint16_t start, uint16_t rel, uint16_t qty) {
    std::vector<uint16_t> buf(qty, 0);
    assert(reg.access().holding(static_cast<uint16_t>(start + rel), qty, buf.data(),
                                panel::Access::Write) == panel::Result::Ok);
}

int test_route_holding_dirty() {
    panel::TestRegistrar reg;
    reg.reset();
    panel::ButtonBank<4> bank;
    assert(bank.register_mb(reg, 500, 1100, 2100));

    bank.dirty().take([](size_t) {});
    route_write(reg, 500, panel::ButtonBank<4>::offset<panel::Enabled>(), 1);
    assert(bank.dirty().any());
    std::vector<size_t> touched;
    bank.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 1 && touched[0] == 0);

    bank.dirty().take([](size_t) {});
    route_write(reg, 500, panel::ButtonBank<4>::offset<panel::Color>(), 4);
    touched.clear();
    bank.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 4);

    bank.dirty().take([](size_t) {});
    const uint16_t color_last =
        static_cast<uint16_t>(panel::ButtonBank<4>::offset<panel::Color>() + 3);
    route_write(reg, 500, color_last, 2);
    touched.clear();
    bank.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 2);

    panel::ButtonBank<panel::kButtonCount> test_bank;
    reg.reset();
    assert(test_bank.register_mb(reg, 0, 100, 0));
    test_bank.dirty().take([](size_t) {});
    route_write(reg, 0, panel::ButtonBank<panel::kButtonCount>::offset<panel::Text>() + 10, 2);
    touched.clear();
    test_bank.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 1);

    reg.reset();
    assert(bank.register_mb(reg, 500, 1100, 2100));
    bank.dirty().take([](size_t) {});
    route_write(reg, 500, panel::ButtonBank<4>::offset<panel::Enabled>(), 1);
    route_write(reg, 500, panel::ButtonBank<4>::offset<panel::Color>() + 2, 1);
    assert(bank.dirty().any());

    struct BReg : panel::RegisterField<1> {};
    struct BBlk : panel::BlockField<2> {};
    using BlockHoldingBank =
        panel::Bank<3, panel::Holding<BReg, BBlk>, panel::Input<>, panel::Discrete<>,
                    panel::Coils<>>;
    BlockHoldingBank blk_bank;
    reg.reset();
    assert(blk_bank.register_mb(reg, 800));
    blk_bank.dirty().take([](size_t) {});
    route_write(reg, 800, BlockHoldingBank::offset<BBlk>(), 1);
    touched.clear();
    blk_bank.dirty().take([&](size_t i) { touched.push_back(i); });
    assert(touched.size() == 3);
    return 0;
}

} // namespace

int run_bank_new_tests() {
    assert(test_layout() == 0);
    assert(test_initial_dirty() == 0);
    assert(test_storage_sizes() == 0);
    assert(test_get_set() == 0);
    assert(test_register_mb_and_no_addr() == 0);
    assert(test_route_holding_dirty() == 0);
    return 0;
}