#pragma once
#include "Parameters.h"
#include "State.h"
#include <memory>
#include <string>
#include <vector>

namespace nightrig {

/** Audio + optional sidechain for one process call. */
struct ProcessContext {
    float* const* channels = nullptr;
    int numChannels = 0;
    int numSamples = 0;
    const float* const* sidechain = nullptr;
    int numSidechainChannels = 0;
    bool offline = false;     // host offline bounce
    double bpm = 0.0;         // host tempo; 0 = unknown
    double beat = 0.0;        // song position of the first sample in quarter notes
    bool playing = false;     // the transport runs and beat is valid
};

/** Every Nightrig effect/instrument implements this interface in the shared
    core. Format wrappers (VST3/AU/AAX/CLAP/native/Standalone) only adapt it. */
class Module {
public:
    virtual ~Module() = default;

    virtual std::string moduleId() const = 0;     // stable, e.g. "nightrig.eq"
    virtual std::string displayName() const = 0;  // e.g. "Nightrig EQ"
    virtual int stateVersion() const = 0;
    virtual std::vector<Migration> migrations() const { return {}; }

    virtual ParameterStore& params() noexcept = 0;
    const ParameterStore& params() const noexcept { return const_cast<Module*>(this)->params(); }

    /** Non-RT. Allocates everything the audio thread will need. */
    virtual void prepare(double sampleRate, int maxBlockSize, int numChannels) = 0;
    virtual void reset() noexcept = 0;
    /** RT. Never allocates, locks, logs or does I/O. */
    virtual void process(ProcessContext& ctx) noexcept = 0;

    /** Exact latency for the current mode (CLAUDE.md §6 Latency). */
    virtual int latencySamples() const noexcept = 0;
    virtual double tailSeconds() const noexcept = 0;
    virtual bool supportsSidechain() const noexcept { return false; }

    /** Background work (kernel design, IR loading...). Call from one non-RT
        thread at a time, e.g. a 30 Hz timer, and never during prepare(). Returns true if something was updated. */
    virtual bool updateNonRealtime() { return false; }
    /** Real-time playback: shortest time between two updates that did something. Changes in
        between are merged, the latest value wins. Offline renders update on every block. */
    virtual double updateIntervalSeconds() const noexcept { return 0.0; }

    std::string saveState(const StateMap& meta = {}) const {
        return state::serialise(params(), moduleId(), stateVersion(), meta);
    }
    state::LoadResult loadState(const std::string& text) {
        return state::deserialise(text, params(), moduleId(), stateVersion(), migrations());
    }
};

using ModulePtr = std::unique_ptr<Module>;

} // namespace nightrig
