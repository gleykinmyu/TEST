#pragma once

#include "mb/register_access.h"

#include <vector>

namespace panel {

// AreaTable::kMaxAreas — общий лимит 16 областей (не на тип).
class TestRegistrar {
public:
    void reset() {
        access_ = RegisterAccess{};
        specs_.clear();
    }

    bool add_areas(const AreaSpec* specs, size_t n) {
        if (specs == nullptr || !access_.add_areas(specs, n)) {
            return false;
        }
        specs_.insert(specs_.end(), specs, specs + n);
        return true;
    }

    RegisterAccess& access() { return access_; }
    const RegisterAccess& access() const { return access_; }
    const AreaTable& table() const { return access_.areas(); }
    const std::vector<AreaSpec>& all_specs() const { return specs_; }

private:
    RegisterAccess access_;
    std::vector<AreaSpec> specs_;
};

} // namespace panel