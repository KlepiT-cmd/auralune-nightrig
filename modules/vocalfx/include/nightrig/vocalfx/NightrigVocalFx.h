// Nightrig Vocal FX — effects for a recorded or live voice: clean-up, tuning, harmonies, vocoder, doubling and space.
// It processes audio and takes no MIDI; harmonies and synthesiser voices follow the notes that are sung.
#pragma once
#include "PitchEngine.h"
#include "VocalVoice.h"
#include "VoiceFx.h"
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

namespace nightrig::vocalfx {

class NightrigVocalFx final : public Module {
public:
    static constexpr const char* kModuleId = "nightrig.vocalfx";
    static constexpr int kStateVersion = 1;
    static constexpr int kChunk = kBlock;    // controls are re-evaluated this often (samples)

    NightrigVocalFx();

    std::string moduleId() const override { return kModuleId; }
    std::string displayName() const override { return "Nightrig Vocal FX"; }
    int stateVersion() const override { return kStateVersion; }
    ParameterStore& params() noexcept override { return params_; }

    void prepare(double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() noexcept override;
    void process(ProcessContext& ctx) noexcept override;
    /** The same in every quality mode. Tune adds PitchHead::kDelaySeconds while it is on. */
    int latencySamples() const noexcept override { return drive_.latency() + (tuneOn_.load(std::memory_order_relaxed) ? tuneDelay_ : 0); }
    double tailSeconds() const noexcept override;

    float inputPeak() noexcept { return inPeak_.exchange(0.0f); }   // UI meters: peak since the last call
    float outputPeak() noexcept { return outPeak_.exchange(0.0f); }
    float reductionDb() const noexcept { return reduction_.load(std::memory_order_relaxed); } // compressor
    float essDb() const noexcept { return ess_.load(std::memory_order_relaxed); }             // de-esser
    float sungNote() const noexcept { return sung_.load(std::memory_order_relaxed); }         // MIDI note, 0 = none
    float tunedNote() const noexcept { return tuned_.load(std::memory_order_relaxed); }       // after Tune, 0 = none
    double sampleRate() const noexcept { return sr_; }

    static std::vector<ParamSpec> makeSpecs();
    static const char* voiceKnobId(int knob) noexcept;
    /** Complete starting point for one kind of voice: every sound setting except trims, quality, key and scale. */
    static std::vector<std::pair<std::string, float>> starterSettings(int voice);

private:
    struct Index {
        int voice, key, scale, inGain, outGain, quality, bypass, delta, match,
            cleanOn, cleanLowCut, cleanEss, cleanPop, cleanBreath, cleanGate,
            tuneOn, tuneAmount, tuneSpeed, tuneShift, tuneFormant,
            compOn, compSquash, compSpeed, compMix, compLevel,
            driveOn, driveType, driveGain, driveTone, driveLevel, driveMix,
            harmonyOn, harmonyType, harmonySpread, harmonyFormant, harmonyLevel,
            robotOn, robotType, robotPitch, robotTone, robotSmear, robotMix,
            doubleOn, doubleType, doubleLoose, doubleWidth, doubleLevel,
            speakerOn, speakerType, speakerSize, speakerDirt, speakerCrush, speakerMix,
            chopOn, chopType, chopRate, chopShape, chopMix, modOn, modType, modRate, modDepth, modMix,
            delayOn, delayTime, delaySync, delayFeedback, delayTone, delayDuck, delayMix, delayMode,
            reverbOn, reverbType, reverbDecay, reverbTone, reverbDuck, reverbMix;
        std::array<int, kNumVoiceKnobs> knob;
    };
    void processChunk(float* const* ch, int nch, int n) noexcept;
    double delaySeconds(double bpm) const noexcept;
    pedals::DriveSection::Settings driveSettings() const noexcept;

    ParameterStore params_;
    Index idx_{};
    double sr_ = 48000.0;
    int maxBlock_ = 0, channels_ = 0, tuneDelay_ = 960;

    LinearSmoother inGain_, outGain_, tuneMix_;
    std::array<pedals::DelayLine, 2> dryLines_; // keeps bypass and delta in step while Tune is switched
    std::vector<std::vector<float>> dry_;
    CleanUp clean_;
    MonoKey monoKey_;
    pedals::DelayLine keyDelay_;             // the ducker acts on the delayed voice
    PitchTracker tracker_;
    VoiceMemory memory_;
    PitchHead tune_;
    Harmonies harmonies_;
    VoiceTone tone_, harmonyTone_;
    Leveller comp_;
    pedals::DriveSection drive_;
    TalkingSynth robot_;
    Doubler double_;
    SmallSpeaker speaker_;
    pedals::Chopper chop_;
    pedals::Beat beat_;                      // at the start of the current chunk
    pedals::Modulation mod_;
    Ducker ducker_;
    std::array<LinearSmoother, 2> duck_;     // depth for delay and reverb
    pedals::Delay delay_;
    pedals::Reverb reverb_;
    OutputStage output_;
    std::atomic<bool> tuneOn_{ false };
    std::atomic<double> bpm_{ 0.0 };         // last host tempo, for the tail
    std::atomic<bool> delayRinging_{ false }, reverbRinging_{ false }; // switched off but still audible
    std::atomic<float> inPeak_{ 0.0f }, outPeak_{ 0.0f }, reduction_{ 0.0f }, ess_{ 0.0f }, sung_{ 0.0f }, tuned_{ 0.0f };
};

} // namespace nightrig::vocalfx
