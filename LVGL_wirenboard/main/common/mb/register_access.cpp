#include "mb/register_access.h"

#include "mb/bits.h"
#include "mb/reg_lock.h"

#include <cstring>

namespace panel {

bool RegisterAccess::add_areas(const AreaSpec* specs, size_t n) {
    if (frozen_ || specs == nullptr) {
        return false;
    }
    if (!areas_.validate(specs, n)) {
        return false;
    }
    areas_.add(specs, n);
    return true;
}

void RegisterAccess::freeze() {
    frozen_ = true;
}

void RegisterAccess::set_write_hook(WriteHook hook, void* ctx) {
    hook_ = hook;
    hook_ctx_ = ctx;
}

Result RegisterAccess::holding(uint16_t addr, uint16_t count, uint16_t* data, Access mode) {
    return regs(AreaType::Holding, addr, count, data, mode);
}

Result RegisterAccess::input(uint16_t addr, uint16_t count, uint16_t* data) {
    return regs(AreaType::Input, addr, count, data, Access::Read);
}

Result RegisterAccess::discrete(uint16_t addr, uint16_t count, uint8_t* data) {
    return bits(AreaType::Discrete, addr, count, data, Access::Read);
}

Result RegisterAccess::coils(uint16_t addr, uint16_t count, uint8_t* data, Access mode) {
    return bits(AreaType::Coils, addr, count, data, mode);
}

Result RegisterAccess::regs(AreaType type, uint16_t addr, uint16_t count, uint16_t* data,
                            Access mode) {
    if (count == 0) {
        return Result::IllegalAddress;
    }
    if (data == nullptr) {
        return Result::DeviceFailure;
    }
    const AreaSpec* area = areas_.find(type, addr, count);
    if (area == nullptr) {
        return Result::IllegalAddress;
    }
    const uint16_t rel = static_cast<uint16_t>(addr - area->start);
    auto* mem = static_cast<uint16_t*>(area->mem);
    if (mode == Access::Read) {
        RegGuard guard;
        for (uint16_t i = 0; i < count; ++i) {
            data[i] = mem[rel + i];
        }
        return Result::Ok;
    }
    {
        RegGuard guard;
        for (uint16_t i = 0; i < count; ++i) {
            mem[rel + i] = data[i];
        }
        if (area->sink != nullptr) {
            area->sink(area->ctx, rel, count);
        }
    }
    if (hook_ != nullptr) {
        hook_(hook_ctx_);
    }
    return Result::Ok;
}

Result RegisterAccess::bits(AreaType type, uint16_t addr, uint16_t count, uint8_t* data,
                            Access mode) {
    if (count == 0) {
        return Result::IllegalAddress;
    }
    if (data == nullptr) {
        return Result::DeviceFailure;
    }
    const AreaSpec* area = areas_.find(type, addr, count);
    if (area == nullptr) {
        return Result::IllegalAddress;
    }
    const uint16_t rel = static_cast<uint16_t>(addr - area->start);
    auto* mem = static_cast<uint8_t*>(area->mem);
    const size_t out_bytes = bit_storage_bytes(count);
    if (mode == Access::Read) {
        std::memset(data, 0, out_bytes);
        RegGuard guard;
        for (uint16_t k = 0; k < count; ++k) {
            if (get_bit(mem, rel + k)) {
                data[k / 8] |= static_cast<uint8_t>(1u << (k % 8));
            }
        }
        return Result::Ok;
    }
    {
        RegGuard guard;
        for (uint16_t k = 0; k < count; ++k) {
            const bool bit = (data[k / 8] & static_cast<uint8_t>(1u << (k % 8))) != 0;
            set_bit(mem, rel + k, bit);
        }
        if (area->sink != nullptr) {
            area->sink(area->ctx, rel, count);
        }
    }
    if (hook_ != nullptr) {
        hook_(hook_ctx_);
    }
    return Result::Ok;
}

} // namespace panel