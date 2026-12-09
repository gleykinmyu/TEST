#pragma once

#include "mb/bank.h"
#include "mb/field.h"
#include "ui/props.h"

namespace panel {

struct ClickCounter : RegisterField<1> {};
struct Pressed : BitField {};

template<size_t N>
using ButtonBank =
    Bank<N, Holding<Enabled, Color, Text>, Input<ClickCounter>, Discrete<Pressed>>;

} // namespace panel