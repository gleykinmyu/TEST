#pragma once

#include <cstdint>

namespace panel {

inline uint8_t esp_check_fc16_pdu(const uint8_t* pdu, uint16_t len) {
    if (len < 6) {
        return 0x03;
    }
    const uint16_t qty = static_cast<uint16_t>((static_cast<uint16_t>(pdu[3]) << 8) | pdu[4]);
    const uint8_t byte_count = pdu[5];
    if (qty < 1 || qty > 123 || byte_count != qty * 2) {
        return 0x03;
    }
    if (len != static_cast<uint16_t>(6 + byte_count)) {
        return 0x03;
    }
    return 0;
}

inline uint8_t esp_check_fc15_pdu(const uint8_t* pdu, uint16_t len) {
    if (len < 6) {
        return 0x03;
    }
    const uint16_t qty = static_cast<uint16_t>((static_cast<uint16_t>(pdu[3]) << 8) | pdu[4]);
    const uint8_t byte_count = pdu[5];
    const unsigned expected_bc = (qty + 7) / 8;
    if (qty < 1 || qty > 0x07B0 || byte_count != expected_bc) {
        return 0x03;
    }
    if (len != static_cast<uint16_t>(6 + byte_count)) {
        return 0x03;
    }
    return 0;
}

} // namespace panel