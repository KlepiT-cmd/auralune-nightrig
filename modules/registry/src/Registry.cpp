#include "nightrig/modules/Registry.h"
#include "nightrig/amp/NightrigAmp.h"
#include "nightrig/eq/NightrigEq.h"
#include "nightrig/keysfx/NightrigKeysFx.h"

namespace nightrig {

const std::vector<ModuleInfo>& availableModules() {
    static const std::vector<ModuleInfo> list = {
        { eq::NightrigEq::kModuleId, "Nightrig EQ", "Mixing / EQ", 0 },
        { amp::NightrigAmp::kModuleId, "Nightrig Amp", "Guitar & bass", 3 },
        { keysfx::NightrigKeysFx::kModuleId, "Nightrig Keys FX", "Keyboards", 3 },
    };
    return list;
}

ModulePtr createModule(const std::string& id) {
    if (id == eq::NightrigEq::kModuleId) return std::make_unique<eq::NightrigEq>();
    if (id == amp::NightrigAmp::kModuleId) return std::make_unique<amp::NightrigAmp>();
    if (id == keysfx::NightrigKeysFx::kModuleId) return std::make_unique<keysfx::NightrigKeysFx>();
    return nullptr;
}

} // namespace nightrig
