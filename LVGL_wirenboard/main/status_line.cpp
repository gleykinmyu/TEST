#include "status_line.hpp"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace status_line {
namespace {

std::mutex g_mu;
char g_text[kMaxLen + 1]{};
char g_last_taken[kMaxLen + 1]{};
bool g_dirty = false;

void post_locked(const char* text) {
    if (text == nullptr) {
        return;
    }
    std::strncpy(g_text, text, kMaxLen);
    g_text[kMaxLen] = '\0';
    g_dirty = true;
}

} // namespace

void post(const char* text) {
    std::lock_guard<std::mutex> lock(g_mu);
    post_locked(text);
}

void postf(const char* fmt, ...) {
    if (fmt == nullptr) {
        return;
    }
    char buf[kMaxLen + 1];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    std::lock_guard<std::mutex> lock(g_mu);
    post_locked(buf);
}

bool take(char* dst, size_t dst_cap) {
    if (dst == nullptr || dst_cap == 0) {
        return false;
    }
    std::lock_guard<std::mutex> lock(g_mu);
    if (!g_dirty || std::strncmp(g_text, g_last_taken, kMaxLen) == 0) {
        return false;
    }
    std::strncpy(dst, g_text, dst_cap - 1);
    dst[dst_cap - 1] = '\0';
    std::strncpy(g_last_taken, g_text, kMaxLen);
    g_last_taken[kMaxLen] = '\0';
    g_dirty = false;
    return true;
}

} // namespace status_line