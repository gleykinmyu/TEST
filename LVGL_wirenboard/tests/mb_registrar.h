#pragma once

#include "mb/mb_areas.h"

#include <vector>

namespace panel {

// AreaTable::kMaxAreas — общий лимит 16 областей (не на тип).
class TestRegistrar {
public:
    void reset() {
        table_.clear();
        specs_.clear();
    }

    bool add_areas(const AreaSpec* specs, size_t n) {
        if (specs == nullptr || !table_.validate(specs, n)) {
            return false;
        }
        table_.add(specs, n);
        specs_.insert(specs_.end(), specs, specs + n);
        return true;
    }

    AreaTable& table() { return table_; }
    const AreaTable& table() const { return table_; }
    const std::vector<AreaSpec>& all_specs() const { return specs_; }

private:
    AreaTable table_;
    std::vector<AreaSpec> specs_;
};

} // namespace panel