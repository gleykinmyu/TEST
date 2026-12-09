#pragma once

#include "mb/bank.h"
#include "mb/field.h"
#include "ui/props.h"

namespace panel {

struct State : RegisterField<1> {};

template<size_t N>
using LedBank = Bank<N, Holding<Color, State>, Input<>, Discrete<>>;

} // namespace panel