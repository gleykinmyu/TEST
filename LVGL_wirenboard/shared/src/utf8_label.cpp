#include "utf8_label.h"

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
        if (p + 1 > end) {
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
        if (p + 2 > end) {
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
    const size_t n = text.size() < kLabelByteLen ? text.size() : kLabelByteLen;
    for (size_t i = 0; i < n; ++i) {
        out.data[i] = static_cast<uint16_t>(static_cast<uint8_t>(text[i]));
    }
    return out;
}

std::string label_unpack(const LabelRegs& regs) {
    std::string s;
    s.reserve(kLabelByteLen);
    for (size_t i = 0; i < kLabelRegCount; ++i) {
        const uint8_t b = static_cast<uint8_t>(regs.data[i] & 0xFF);
        if (b == 0x00 || b == 0xFF) {
            break;
        }
        s.push_back(static_cast<char>(b));
    }
    return s;
}

LabelApplyResult label_apply_raw(std::string& current, const uint8_t new_bytes[kLabelByteLen]) {
    if (!utf8_valid(new_bytes, kLabelByteLen)) {
        return LabelApplyResult::InvalidUtf8;
    }
    size_t end = kLabelByteLen;
    for (size_t i = 0; i < kLabelByteLen; ++i) {
        if (new_bytes[i] == 0x00) {
            end = i;
            break;
        }
    }
    current.assign(reinterpret_cast<const char*>(new_bytes), end);
    return LabelApplyResult::Ok;
}

std::vector<uint16_t> label_bytes_to_regs(const uint8_t* bytes, size_t len) {
    std::vector<uint16_t> regs;
    regs.reserve(len);
    for (size_t i = 0; i < len; ++i) {
        regs.push_back(bytes[i]);
    }
    return regs;
}

void label_regs_to_bytes(const uint16_t* regs, size_t reg_count, uint8_t* out, size_t out_len) {
    const size_t n = reg_count < out_len ? reg_count : out_len;
    for (size_t i = 0; i < n; ++i) {
        out[i] = static_cast<uint8_t>(regs[i] & 0xFF);
    }
    for (size_t i = n; i < out_len; ++i) {
        out[i] = 0;
    }
}

} // namespace panel