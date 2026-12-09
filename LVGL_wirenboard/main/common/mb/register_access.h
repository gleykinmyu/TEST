#pragma once

#include "mb/mb_areas.h"

#include <cstddef>
#include <cstdint>

namespace panel {

// Zero-based addresses; count in registers (holding/input) or bits (discrete/coils).
// Register buffers are native uint16_t; bit buffers are LSB-first packed (bit 0 = first bit).
// No area, out-of-range, count==0, or address overflow → IllegalAddress; null data → DeviceFailure;
// failed writes leave memory unchanged. No Modbus PDU/FC limits here (adapter responsibility).

enum class Access : uint8_t { Read, Write };
enum class Result : uint8_t { Ok, IllegalAddress, IllegalValue, DeviceFailure };

class RegisterAccess {
public:
    using WriteHook = void (*)(void* ctx);

    bool add_areas(const AreaSpec* specs, size_t n);
    void freeze();
    bool frozen() const { return frozen_; }
    size_t size() const { return areas_.size(); }
    void set_write_hook(WriteHook hook, void* ctx);
    const AreaTable& areas() const { return areas_; }

    Result holding(uint16_t addr, uint16_t count, uint16_t* data, Access mode);
    Result input(uint16_t addr, uint16_t count, uint16_t* data);
    Result discrete(uint16_t addr, uint16_t count, uint8_t* data);
    Result coils(uint16_t addr, uint16_t count, uint8_t* data, Access mode);

private:
    Result regs(AreaType type, uint16_t addr, uint16_t count, uint16_t* data, Access mode);
    Result bits(AreaType type, uint16_t addr, uint16_t count, uint8_t* data, Access mode);

    AreaTable areas_{};
    WriteHook hook_{nullptr};
    void* hook_ctx_{nullptr};
    bool frozen_{false};
};

} // namespace panel