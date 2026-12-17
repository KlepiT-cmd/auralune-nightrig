#pragma once
#include "Parameters.h"
#include <functional>
#include <map>
#include <string>

namespace nightrig {

/** Raw key/value view of a serialised state, used by migrations. */
using StateMap = std::map<std::string, std::string>;

/** One migration step: upgrades a state map from version (to - 1) to `to`. */
struct Migration {
    int toVersion;
    std::function<void(StateMap&)> apply;
};

/** Versioned, human-readable state/preset format ("NIGHTRIG-STATE").
    Layout (UTF-8, one entry per line):
        NIGHTRIG-STATE
        module=nightrig.eq
        version=1
        meta.name=...          (optional preset metadata, meta.* keys)
        <param id>=<value>
    Unknown keys are ignored, missing parameters take their defaults, and
    older versions are upgraded through the module's migration chain. */
namespace state {

std::string serialise(const ParameterStore& params, const std::string& moduleId, int version,
                      const StateMap& meta = {});

struct LoadResult {
    bool ok = false;
    std::string error;
    int loadedVersion = 0;
    StateMap meta;
};

LoadResult deserialise(const std::string& text, ParameterStore& params, const std::string& moduleId,
                       int currentVersion, const std::vector<Migration>& migrations);

/** Parse into a map without applying (for preset browsers / diff view). */
bool parse(const std::string& text, StateMap& out, std::string& error);

/** Keys whose values differ between two states (preset diff view, CLAUDE.md §5). */
std::vector<std::string> diff(const StateMap& a, const StateMap& b);

} // namespace state
} // namespace nightrig
