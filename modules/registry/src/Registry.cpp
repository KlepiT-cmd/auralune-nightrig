#include "nightrig/modules/Registry.h"
#include "nightrig/amp/NightrigAmp.h"
#include "nightrig/drumfx/NightrigDrumFx.h"
#include "nightrig/eq/NightrigEq.h"
#include "nightrig/keysfx/NightrigKeysFx.h"
#include "nightrig/vocalfx/NightrigVocalFx.h"

namespace nightrig {

const std::vector<ModuleInfo>& availableModules() {
    static const std::vector<ModuleInfo> list = {
        { eq::NightrigEq::kModuleId, "Nightrig EQ", "Mixing / EQ", 0 },
        { amp::NightrigAmp::kModuleId, "Nightrig Amp", "Guitar & bass", 3 },
        { keysfx::NightrigKeysFx::kModuleId, "Nightrig Keys FX", "Keyboards", 3 },
        { drumfx::NightrigDrumFx::kModuleId, "Nightrig Drum FX", "Drums", 3 },
        { vocalfx::NightrigVocalFx::kModuleId, "Nightrig Vocal FX", "Vocals", 3 },
    };
    return list;
}

ModulePtr createModule(const std::string& id) {
    if (id == eq::NightrigEq::kModuleId) return std::make_unique<eq::NightrigEq>();
    if (id == amp::NightrigAmp::kModuleId) return std::make_unique<amp::NightrigAmp>();
    if (id == keysfx::NightrigKeysFx::kModuleId) return std::make_unique<keysfx::NightrigKeysFx>();
    if (id == drumfx::NightrigDrumFx::kModuleId) return std::make_unique<drumfx::NightrigDrumFx>();
    if (id == vocalfx::NightrigVocalFx::kModuleId) return std::make_unique<vocalfx::NightrigVocalFx>();
    return nullptr;
}

} // namespace nightrig
