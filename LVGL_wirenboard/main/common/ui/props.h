#pragma once

#include "mb/field.h"

namespace panel {

inline constexpr size_t kTextRegs = 32;

struct Enabled : RegisterField<1> {};
struct Color : RegisterField<1> {};
struct Text : RegisterField<32> {};

} // namespace panel