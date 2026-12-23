// Nightrig Drum FX — effects for drum tracks: whole kits, single drums, percussion and drum machines.
// It processes an existing track and can put a synthesised drum under each hit; it takes no MIDI.
#pragma once
#include "DrumVoice.h"
#include "HitLayer.h"
#include "nightrig/core/Module.h"
#include "nightrig/core/MonoKey.h"
#include "nightrig/core/OutputStage.h"
#include "nightrig/core/Platform.h"
#include "nightrig/pedals/DriveSection.h"
#include "nightrig/pedals/HybridFx.h"
#include <atomic>
#include <string>
#include <utility>
#include <vector>

namespace nightrig::drumfx {

class NightrigDrumFx final : public Module {
public:
    static constexpr const char* kModuleId = "nightrig.drumfx";
    static constexpr int kStateVersion = 1;
    static constexpr int kChunk = pedals::DriveSection::kChunk; // controls are re-evaluated this often (samples)

    NightrigDrumFx();

    std::string moduleId() const override { return kModuleId; }
    std::string displayName() const override { return "Nightrig Drum FX"; }
    int stateVersion() const override { return kStateVersion; }
    ParameterStore& params() noexcept override { return params_; }

    void prepare(double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() noexcept override;
    void process(ProcessContext& ctx) noexcept override;
    /** The same in every quality mode, so switching never shifts the track. */
    int latencySamples() const noexcept override { return drive_.latency(); }
    double tailSeconds() const noexcept override;

    float inputPeak() noexcept { return inPeak_.exchange(0.0f); }   // UI meters: peak since the last call
    float outputPeak() noexcept { return outPeak_.exchange(0.0f); }
    float reductionDb() const noexcept { return reduction_.load(std::memory_order_relaxed); } // compressor
    float gateGain() const noexcept { return gateGain_.load(std::memory_order_relaxed); }     // 1 = open
    int layerHits() const noexcept { return hits_.load(std::memory_order_relaxed); }          // counts up
    double sampleRate() const noexcept { return sr_; }

    static std::vector<ParamSpec> makeSpecs();
    static const char* voiceKnobId(int knob) noexcept;
    /** Complete starting point for one kind of drum: every sound setting except trims and quality. */
    static std::vector<std::pair<std::string, float>> starterSettings(int drum);

private:
    struct Index {
        int drum, inGain, outGain, quality, bypass, delta, match, gateOn, gateThreshold, gateHold, gateRelease, gateRange,
            compOn, compSquash, compAttack, compRelease, compMix, compLevel, driveOn, driveType, driveGain, driveTone, driveLevel, driveMix,
            layerOn, layerType, layerFocus, layerSense, layerTune, layerDecay, layerLevel, layerDirect,
            lofiOn, lofiBits, lofiRate, lofiMix, chopOn, chopType, chopRate, chopShape, chopMix, modOn, modType, modRate, modDepth, modMix,
            delayOn, delayTime, delaySync, delayFeedback, delayTone, delayMix, delayMode, reverbOn, reverbType, reverbDecay, reverbTone, reverbHold, reverbMix;
        std::array<int, kNumVoiceKnobs> voice;
    };
    void processChunk(float* const* ch, int nch, int n) noexcept;
    double delaySeconds(double bpm) const noexcept;
    pedals::DriveSection::Settings driveSettings() const noexcept;

    ParameterStore params_;
    Index idx_{};
    double sr_ = 48000.0;
    int maxBlock_ = 0, channels_ = 0;

    LinearSmoother inGain_, outGain_;
    DrumGate gate_;
    DrumVoice voice_;
    BusCompressor comp_;
    pedals::DriveSection drive_;
    MonoKey monoKey_;
    pedals::DelayLine keyDelay_;             // lines the key up with the output of the drive
    HitLayer layer_;
    pedals::LoFi lofi_;
    pedals::Chopper chop_;
    pedals::Beat beat_;                      // at the start of the current chunk
    pedals::Modulation mod_;
    pedals::Delay delay_;
    ReverbGate reverbGate_;
    pedals::Reverb reverb_;
    OutputStage output_;
    std::atomic<double> bpm_{ 0.0 };         // last host tempo, for the tail
    std::atomic<double> layerRinging_{ 0.0 }; // seconds the layer still sounds
    std::atomic<bool> delayRinging_{ false }, reverbRinging_{ false }; // switched off but still audible
    std::atomic<float> inPeak_{ 0.0f }, outPeak_{ 0.0f }, reduction_{ 0.0f }, gateGain_{ 1.0f };
    std::atomic<int> hits_{ 0 };
};

} // namespace nightrig::drumfx
