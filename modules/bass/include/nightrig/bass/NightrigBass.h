// Nightrig Bass — bass amplifier heads, cabinets, DI blend and effects (CLAUDE.md §4.7.8).
// It processes a bass track (electric, upright or synth); it takes no MIDI.
#pragma once
#include "BassModels.h"
#include "nightrig/amp/CabStage.h"
#include "nightrig/amp/HeadEngine.h"
#include "nightrig/amp/NoiseGate.h"
#include "nightrig/core/Module.h"
#include "nightrig/core/OutputStage.h"
#include "nightrig/core/Platform.h"
#include "nightrig/core/Smoother.h"
#include "nightrig/pedals/BassFx.h"
#include "nightrig/pedals/HybridFx.h"
#include "nightrig/pedals/SpacePedals.h"
#include <array>
#include <atomic>
#include <string>
#include <vector>

namespace nightrig::bass {

class NightrigBass final : public Module, public amp::UserIrHost {
public:
    static constexpr const char* kModuleId = "nightrig.bass";
    static constexpr int kStateVersion = 1;
    static constexpr int kCabMatched = 0, kCabUser = 1;     // the cabinets follow, so that more can be appended
    static constexpr int kChunk = 32;                       // controls are re-evaluated this often (samples)

    NightrigBass();

    std::string moduleId() const override { return kModuleId; }
    std::string displayName() const override { return "Nightrig Bass"; }
    int stateVersion() const override { return kStateVersion; }
    ParameterStore& params() noexcept override { return params_; }

    void prepare(double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() noexcept override;
    void process(ProcessContext& ctx) noexcept override;
    int latencySamples() const noexcept override { return latency_.load(std::memory_order_acquire); }
    double tailSeconds() const noexcept override;
    bool updateNonRealtime() override;

    bool setUserIr(std::vector<float> samples, double sampleRate) override { return cab_.setUserIr(std::move(samples), sampleRate); }
    int userCabChoice() const noexcept override { return kCabUser; }
    double updateIntervalSeconds() const noexcept override { return 0.1; } // as in Nightrig Amp
    bool hasUserIr() const { return cab_.hasUserIr(); }
    /** The cabinet in use after resolving "Matched"; meaningless with a user IR. */
    int resolvedCab() const noexcept;

    float inputPeak() noexcept { return inPeak_.exchange(0.0f); }   // UI meters: peak since the last call
    float outputPeak() noexcept { return outPeak_.exchange(0.0f); }
    /** The note the octaver and the synth hear, in Hz; 0 = none (UI). */
    float noteHz() const noexcept { return note_.load(std::memory_order_relaxed); }
    double sampleRate() const noexcept { return sr_; }

    static std::vector<ParamSpec> makeSpecs();
    static const char* knobId(int knob) noexcept;

private:
    struct Index {
        int head, mode, bright, deep, sag, bias, inGain, inSource, gate, cabOn, cab, mic, micPos, micDist, room, outGain, diMix, spaceLows,
            quality, bypass, delta, match, compOn, compSustain, compLevel, octOn, octSub, octUp, octDry, octTone,
            filterOn, filterType, filterSense, filterFreq, filterReso, filterMix, synthOn, synthType, synthCutoff, synthSense, synthReso, synthMix,
            driveOn, driveType, driveGain, driveTone, driveLevel, driveBlend, driveLows, chopOn, chopType, chopRate, chopShape, chopMix,
            modOn, modType, modRate, modDepth, modMix, delayOn, delayTime, delaySync, delayFeedback, delayTone, delayMix, delayMode,
            reverbOn, reverbType, reverbDecay, reverbTone, reverbMix;
        std::array<int, amp::kNumKnobs> knobs;
    };
    void processChunk(float* const* ch, int nch, int n) noexcept;
    void processFront(int n) noexcept;
    void processSpace(float* const* ch, int nch, int n) noexcept;
    void updateSelection() noexcept;
    amp::DriveSettings driveSettings() const noexcept;
    double delaySeconds(double bpm) const noexcept;

    ParameterStore params_;
    Index idx_{};
    double sr_ = 48000.0;
    int maxBlock_ = 0, channels_ = 0;

    amp::HeadEngine engine_;
    int factor_ = 0, source_ = 0;
    int warmUp_ = 0;                     // samples left before a switched head fades in
    std::array<LinearSmoother, amp::kNumKnobs> knobs_;
    LinearSmoother inGain_, outGain_, sag_, bias_, bright_, deep_, cabMix_, diMix_, switchFade_;
    OutputStage output_;
    amp::NoiseGate gate_;
    amp::CabStage cab_{ kWeightFromHz };
    pedals::Compressor comp_;
    pedals::NoteFollower follower_;
    pedals::Octaver octaver_;
    pedals::EnvelopeFilter filter_;
    pedals::BassSynth synth_;
    pedals::DelayLine di_;               // direct signal, as late as the amplifier
    pedals::Chopper chop_;
    pedals::Beat beat_;                  // at the start of the current chunk
    pedals::LowSplit modLows_, spaceLows_;
    pedals::Modulation mod_;
    pedals::Delay delay_;
    pedals::Reverb reverb_;

    std::array<double, kChunk> in_{}, key_{}, driven_{}, phase_{}, level_{}, increment_{};
    std::vector<float> mono_, direct_;
    std::array<std::vector<float>, 2> wet_;
    std::atomic<double> bpm_{ 0.0 };     // last host tempo, for the tail
    std::atomic<bool> delayRinging_{ false }, reverbRinging_{ false }; // switched off but still audible
    std::atomic<int> latency_{ 0 };
    std::atomic<float> inPeak_{ 0.0f }, outPeak_{ 0.0f }, note_{ 0.0f };
};

} // namespace nightrig::bass
