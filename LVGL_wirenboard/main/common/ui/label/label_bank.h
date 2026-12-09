#pragma once

#include "mb/bank.h"
#include "ui/props.h"

namespace panel {

template<size_t N>
using LabelBank = Bank<N, Holding<Color, Text>, Input<>, Discrete<>>;

} // namespace panel