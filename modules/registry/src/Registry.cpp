#include "nightrig/modules/Registry.h"
#include "nightrig/eq/NightrigEq.h"

namespace nightrig {

const std::vector<ModuleInfo>& availableModules() {
    static const std::vector<ModuleInfo> list = {
        { eq::NightrigEq::kModuleId, "Nightrig EQ", "Mixing / EQ", 0 },
    };
    return list;
}

ModulePtr createModule(const std::string& id) {
    if (id == eq::NightrigEq::kModuleId) return std::make_unique<eq::NightrigEq>();
    return nullptr;
}

} // namespace nightrig
