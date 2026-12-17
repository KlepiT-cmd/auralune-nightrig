#pragma once
#include "nightrig/core/Module.h"
#include <string>
#include <vector>

namespace nightrig {

struct ModuleInfo {
    std::string id;            // stable module id, e.g. "nightrig.eq"
    std::string name;          // "Nightrig EQ"
    std::string category;      // catalogue category (CLAUDE.md §4)
    int phase;                 // roadmap phase (CLAUDE.md §9)
};

/** All modules built into this binary. */
const std::vector<ModuleInfo>& availableModules();
/** Create a module by stable id; nullptr if unknown. */
ModulePtr createModule(const std::string& id);

} // namespace nightrig
