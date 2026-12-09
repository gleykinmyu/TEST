#include "mb/utf8_label.h"

#include <cstring>

namespace panel {

namespace {

bool utf8_decode_one(const uint8_t*& p, const uint8_t* end, uint32_t& cp) {
    if (p >= end) {
        return false;
    }
    const uint8_t c0 = *p++;
    if (c0 < 0x80) {
        cp = c0;
        return true;
    }
    if ((c0 & 0xE0) == 0xC0) {
        if (p >= end) {
            return false;
        }
        const uint8_t c1 = *p++;
        if ((c1 & 0xC0) != 0x80) {
            return false;
        }
        cp = ((c0 & 0x1F) << 6) | (c1 & 0x3F);
        if (cp < 0x80) {
            return false;
        }
        return true;
    }
    if ((c0 & 0xF0) == 0xE0) {
        if (static_cast<size_t>(end - p) < 2) {
            return false;
        }
        const uint8_t c1 = *p++;
        const uint8_t c2 = *p++;
        if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) {
            return false;
        }
        cp = ((c0 & 0x0F) << 12) | ((c1 & 0x3F) << 6) | (c2 & 0x3F);
        if (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF)) {
            return false;
        }
        return true;
    }
    if ((c0 & 0xF8) == 0xF0) {
        if (static_cast<size_t>(end - p) < 3) {
            return false;
        }
        const uint8_t c1 = *p++;
        const uint8_t c2 = *p++;
        const uint8_t c3 = *p++;
        if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80) {
            return false;
        }
        cp = ((c0 & 0x07) << 18) | ((c1 & 0x3F) << 12) | ((c2 & 0x3F) << 6) | (c3 & 0x3F);
        if (cp < 0x10000 || cp > 0x10FFFF) {
            return false;
        }
        return true;
    }
    return false;
}

} // namespace

bool utf8_valid(const uint8_t* data, size_t len) {
    const uint8_t* p = data;
    const uint8_t* end = data + len;
    while (p < end) {
        uint32_t cp = 0;
        if (!utf8_decode_one(p, end, cp)) {
            return false;
        }
    }
    return true;
}

LabelRegs label_pack(const std::string& text) {
    LabelRegs out{};
    const size_t n = text.size() < kTextByteLen ? text.size() : kTextByteLen;
    for (size_t i = 0; i < n; ++i) {
        out.data[i] = static_cast<uint16_t>(static_cast<uint8_t>(text[i]));
    }
    return out;
}

size_t label_regs_to_cstr(const uint16_t* regs, char* out) {
    size_t len = 0;
    for (size_t i = 0; i < kTextRegs; ++i) {
        const uint8_t b = static_cast<uint8_t>(regs[i] & 0xFF);
        if (b == 0x00) {
            break;
        }
        out[len++] = static_cast<char>(b);
    }
    out[len] = '\0';
    return len;
}

size_t label_regs_to_display(const uint16_t* regs, size_t nregs, char* out, size_t out_size) {
    uint8_t bytes[kTextByteLen]{};
    size_t blen = 0;
    for (size_t ri = 0; ri < nregs && blen < kTextByteLen; ++ri) {
        const uint8_t b = static_cast<uint8_t>(regs[ri] & 0xFF);
        if (b == 0x00) {
            break;
        }
        bytes[blen++] = b;
    }

    size_t wrote = 0;
    const auto append_byte = [&](uint8_t b) {
        if (out_size == 0) {
            return;
        }
        if (wrote + 1 < out_size) {
            out[wrote++] = static_cast<char>(b);
        }
    };

    size_t bi = 0;
    while (bi < blen) {
        const uint8_t* cur = bytes + bi;
        const uint8_t* end = bytes + blen;
        uint32_t cp = 0;
        const uint8_t* before = cur;
        if (utf8_decode_one(cur, end, cp)) {
            while (before < cur) {
                append_byte(*before++);
            }
            bi = static_cast<size_t>(cur - bytes);
        } else {
            append_byte(static_cast<uint8_t>('?'));
            ++bi;
        }
    }

    if (out_size > 0) {
        out[wrote < out_size ? wrote : out_size - 1] = '\0';
    }
    return wrote;
}

} // namespace panel