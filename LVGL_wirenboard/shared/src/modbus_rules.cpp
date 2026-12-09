#include "modbus_rules.h"

#include "palette.h"
#include "utf8_label.h"

#include <cstring>

namespace panel {

namespace {

uint16_t read_u16_be(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

void write_u16_be(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v >> 8);
    p[1] = static_cast<uint8_t>(v & 0xFF);
}

} // namespace

uint8_t check_read_regs(const uint8_t* pdu, uint16_t len) {
    if (len != 5) {
        return 0;
    }
    const uint16_t qty = read_u16_be(pdu + 3);
    if (qty == 0) {
        return 0x02;
    }
    return 0;
}

uint8_t check_read_discrete(const uint8_t* pdu, uint16_t len) {
    if (len != 5) {
        return 0;
    }
    const uint16_t start = read_u16_be(pdu + 1);
    const uint16_t qty = read_u16_be(pdu + 3);
    if (qty == 0 || qty > 125) {
        return 0x03;
    }
    if (start > kDiscInputMaxAddr ||
        static_cast<uint32_t>(start) + qty > static_cast<uint32_t>(kDiscInputMaxAddr) + 1) {
        return 0x02;
    }
    return 0;
}

uint8_t prepare_write_single(uint8_t* pdu, uint16_t len, uint16_t& original_value) {
    if (len != 5) {
        return 0;
    }
    const uint16_t reg = read_u16_be(pdu + 1);
    const uint16_t value = read_u16_be(pdu + 3);
    original_value = value;
    if (reg < kHoldEnabledBase + kButtonCount) {
        const uint16_t norm = value != 0 ? static_cast<uint16_t>(1) : static_cast<uint16_t>(0);
        write_u16_be(pdu + 3, norm);
        return 0;
    }
    if (reg < kHoldColorBase + kButtonCount) {
        if (value >= kPaletteCount) {
            return 0x03;
        }
        return 0;
    }
    return 0x02;
}

void restore_write_single(uint8_t* pdu, uint16_t original_value) {
    write_u16_be(pdu + 3, original_value);
}

uint8_t prepare_write_label(uint8_t* pdu, uint16_t& len, uint16_t& original_qty) {
    if (len < 6) {
        return 0;
    }
    const uint16_t start = read_u16_be(pdu + 1);
    const uint16_t qty = read_u16_be(pdu + 3);
    const uint8_t byte_count = pdu[5];
    if (qty < 1 || qty > 123 || byte_count != qty * 2) {
        return 0;
    }
    if (len < static_cast<uint16_t>(6 + byte_count)) {
        return 0x03;
    }

    if (start < kHoldLabelBase ||
        start >= static_cast<uint16_t>(kHoldLabelBase + kButtonCount * kHoldLabelStride)) {
        return 0x02;
    }
    const uint16_t rel = static_cast<uint16_t>(start - kHoldLabelBase);
    if (rel % kHoldLabelStride != 0 || qty > kLabelRegCount) {
        return 0x03;
    }

    uint8_t work[kLabelByteLen]{};
    const uint8_t* src = pdu + 6;
    for (uint16_t i = 0; i < qty; ++i) {
        work[i] = static_cast<uint8_t>(src[i * 2 + 1]);
    }
    if (qty < kLabelRegCount) {
        std::memset(work + qty, 0, kLabelByteLen - qty);
    }

    if (!utf8_valid(work, kLabelByteLen)) {
        return 0x03;
    }
    for (size_t i = 0; i < kLabelByteLen; ++i) {
        if (work[i] == 0x00) {
            if (i + 1 < kLabelByteLen) {
                std::memset(work + i + 1, 0, kLabelByteLen - i - 1);
            }
            break;
        }
    }

    original_qty = qty;
    write_u16_be(pdu + 3, static_cast<uint16_t>(kLabelRegCount));
    pdu[5] = static_cast<uint8_t>(kLabelRegCount * 2);
    uint8_t* dst = pdu + 6;
    for (size_t i = 0; i < kLabelRegCount; ++i) {
        dst[i * 2] = 0;
        dst[i * 2 + 1] = work[i];
    }
    len = kLabelWritePduLen;
    return 0;
}

void restore_write_multi_qty(uint8_t* pdu, uint16_t original_qty) {
    write_u16_be(pdu + 3, original_qty);
}

uint32_t holding_dirty_bits(uint16_t offset, size_t count) {
    if (count == 0) {
        return 0;
    }
    const uint32_t range_end = static_cast<uint32_t>(offset) + static_cast<uint32_t>(count);
    uint32_t bits = 0;
    for (size_t i = 0; i < kButtonCount; ++i) {
        const uint32_t en = holding_enabled_reg(i);
        const uint32_t col = holding_color_reg(i);
        const uint32_t lbl = holding_label_reg(i, 0);
        const uint32_t lbl_end = lbl + kLabelRegCount;
        auto hit = [&](uint32_t reg_start, uint32_t reg_end) {
            return static_cast<uint32_t>(offset) < reg_end && range_end > reg_start;
        };
        if (hit(en, en + 1)) {
            bits |= kDirtyEnabled << i;
        }
        if (hit(col, col + 1)) {
            bits |= kDirtyColor << i;
        }
        if (hit(lbl, lbl_end)) {
            bits |= kDirtyLabel << i;
        }
    }
    return bits;
}

} // namespace panel