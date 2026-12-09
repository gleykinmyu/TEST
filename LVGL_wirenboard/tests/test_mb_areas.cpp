#include "mb/mb_areas.h"
#include "mb_registrar.h"

#include <cassert>
#include <cstdint>
#include <cstring>

namespace {

uint16_t g_holding[10]{};
uint16_t g_input[4]{};
uint8_t g_disc[8]{};

void noop_sink(void* /*ctx*/, uint16_t /*rel*/, uint16_t /*qty*/) {}

int test_fc16() {
    uint8_t pdu[10]{0x10, 0, 1, 0, 2, 4, 0, 0, 0, 0};
    assert(panel::check_fc16_frame(pdu, 10) == 0);

    pdu[5] = 3;
    assert(panel::check_fc16_frame(pdu, 10) == 0x03);

    pdu[5] = 4;
    assert(panel::check_fc16_frame(pdu, 9) == 0x03);
    assert(panel::check_fc16_frame(pdu, 11) == 0x03);

    pdu[4] = 0;
    pdu[5] = 0;
    assert(panel::check_fc16_frame(pdu, 6) == 0x03);

    pdu[4] = 124;
    pdu[5] = 248;
    assert(panel::check_fc16_frame(pdu, 6) == 0x03);
    return 0;
}

int test_area_table_discrete_read() {
    panel::AreaTable table;
    const panel::AreaSpec specs[] = {
        {panel::AreaType::Discrete, 0, 6, g_disc, nullptr, nullptr},
    };
    assert(table.validate(specs, 1));
    table.add(specs, 1);

    assert(table.check_discrete_read(0, 6) == 0);
    assert(table.check_discrete_read(0, 7) == 0x02);
    assert(table.check_discrete_read(5, 1) == 0);
    assert(table.check_discrete_read(6, 1) == 0x02);
    assert(table.check_discrete_read(0, 0) == 0x03);
    assert(table.check_discrete_read(0, 126) == 0x03);
    return 0;
}

int test_area_table_byte_boundary() {
    panel::AreaTable table;
    const panel::AreaSpec s8[] = {{panel::AreaType::Discrete, 0, 8, g_disc, nullptr, nullptr}};
    assert(table.validate(s8, 1));
    table.add(s8, 1);
    assert(table.check_discrete_read(0, 8) == 0);
    assert(table.check_discrete_read(0, 9) == 0x02);

    panel::AreaTable t9;
    const panel::AreaSpec s9[] = {{panel::AreaType::Discrete, 0, 9, g_disc, nullptr, nullptr}};
    assert(t9.validate(s9, 1));
    t9.add(s9, 1);
    assert(t9.check_discrete_read(0, 9) == 0);
    assert(t9.check_discrete_read(0, 10) == 0x02);

    panel::AreaTable t16;
    const panel::AreaSpec s16[] = {{panel::AreaType::Discrete, 0, 16, g_disc, nullptr, nullptr}};
    assert(t16.validate(s16, 1));
    t16.add(s16, 1);
    assert(t16.check_discrete_read(15, 1) == 0);
    assert(t16.check_discrete_read(0, 17) == 0x02);
    return 0;
}

int test_discrete_rounded_overflow() {
    panel::AreaTable table;
    const panel::AreaSpec overflow[] = {
        {panel::AreaType::Discrete, 65533, 3, g_disc, nullptr, nullptr},
    };
    assert(!table.validate(overflow, 1));
    assert(table.size() == 0);

    panel::TestRegistrar reg;
    reg.reset();
    assert(!reg.add_areas(overflow, 1));
    assert(reg.table().size() == 0);

    reg.reset();
    const panel::AreaSpec first[] = {
        {panel::AreaType::Discrete, 0, 4, g_disc, nullptr, nullptr},
    };
    assert(reg.add_areas(first, 1));
    assert(reg.table().size() == 1);
    const panel::AreaSpec overlap[] = {
        {panel::AreaType::Discrete, 3, 4, g_disc, nullptr, nullptr},
    };
    assert(!reg.add_areas(overlap, 1));
    assert(reg.table().size() == 1);
    return 0;
}

int test_adjacent_same_type_rejected() {
    panel::AreaTable table;
    const panel::AreaSpec a[] = {{panel::AreaType::Holding, 0, 10, g_holding, noop_sink, nullptr}};
    assert(table.validate(a, 1));
    table.add(a, 1);
    const panel::AreaSpec touch[] = {
        {panel::AreaType::Holding, 10, 5, g_holding, noop_sink, nullptr},
    };
    assert(!table.validate(touch, 1));

    panel::TestRegistrar reg;
    reg.reset();
    assert(reg.add_areas(a, 1));
    assert(!reg.add_areas(touch, 1));

    panel::AreaTable disc;
    const panel::AreaSpec d0[] = {{panel::AreaType::Discrete, 0, 4, g_disc, nullptr, nullptr}};
    assert(disc.validate(d0, 1));
    disc.add(d0, 1);
    const panel::AreaSpec d1[] = {{panel::AreaType::Discrete, 4, 4, g_disc, nullptr, nullptr}};
    assert(!disc.validate(d1, 1));

    const panel::AreaSpec touch_bits[] = {
        {panel::AreaType::Discrete, 8, 4, g_disc, nullptr, nullptr},
    };
    assert(!disc.validate(touch_bits, 1));
    const panel::AreaSpec gap[] = {{panel::AreaType::Discrete, 9, 4, g_disc, nullptr, nullptr}};
    assert(disc.validate(gap, 1));
    return 0;
}

int test_area_overlap_and_register() {
    panel::TestRegistrar reg;
    reg.reset();
    panel::AreaSpec ok[] = {
        {panel::AreaType::Holding, 0, 10, g_holding, noop_sink, nullptr},
        {panel::AreaType::Input, 1000, 4, g_input, nullptr, nullptr},
        {panel::AreaType::Discrete, 2000, 4, g_disc, nullptr, nullptr},
    };
    assert(reg.add_areas(ok, 3));
    assert(reg.table().check_discrete_read(2000, 4) == 0);

    reg.reset();
    panel::AreaSpec disc_base[] = {
        {panel::AreaType::Discrete, 0, 4, g_disc, nullptr, nullptr},
    };
    assert(reg.add_areas(disc_base, 1));

    panel::AreaSpec disc_overlap[] = {
        {panel::AreaType::Discrete, 4, 4, g_disc, nullptr, nullptr},
    };
    assert(!reg.add_areas(disc_overlap, 1));

    panel::AreaSpec disc_ok[] = {
        {panel::AreaType::Discrete, 9, 4, g_disc, nullptr, nullptr},
    };
    assert(reg.add_areas(disc_ok, 1));

    panel::AreaSpec disc_overlap7[] = {
        {panel::AreaType::Discrete, 7, 4, g_disc, nullptr, nullptr},
    };
    assert(!reg.add_areas(disc_overlap7, 1));

    reg.reset();
    panel::AreaSpec hold_a[] = {
        {panel::AreaType::Holding, 0, 10, g_holding, noop_sink, nullptr},
    };
    assert(reg.add_areas(hold_a, 1));
    panel::AreaSpec hold_overlap[] = {
        {panel::AreaType::Holding, 5, 10, g_holding, noop_sink, nullptr},
    };
    assert(!reg.add_areas(hold_overlap, 1));

    panel::AreaSpec at_limit[] = {
        {panel::AreaType::Holding, 0xFFF0, 17, g_holding, noop_sink, nullptr},
    };
    assert(!reg.add_areas(at_limit, 1));
    return 0;
}

} // namespace

int run_mb_areas_tests() {
    assert(test_fc16() == 0);
    assert(test_discrete_rounded_overflow() == 0);
    assert(test_area_table_discrete_read() == 0);
    assert(test_area_table_byte_boundary() == 0);
    assert(test_adjacent_same_type_rejected() == 0);
    assert(test_area_overlap_and_register() == 0);
    return 0;
}