#pragma once

#include <cstddef>

/// Thread-safe single-line status text (writers: Modbus/diag; reader: LVGL task).
namespace status_line {

inline constexpr size_t kMaxLen = 120;

void post(const char* text);
void postf(const char* fmt, ...);

/// Copy pending text into @p dst if updated since last take; returns true if @p dst filled.
bool take(char* dst, size_t dst_cap);

} // namespace status_line