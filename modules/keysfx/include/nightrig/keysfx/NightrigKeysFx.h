// Nightrig Keys FX — effects for piano, electric piano, organ, clav and synth.
// It processes an existing keyboard track; it does not play notes itself.
#pragma once
#include "KeyVoice.h"
#include "nightrig/core/Module.h"
#include "nightrig/core/OutputStage.h"
#include "nightrig/core/Oversampler.h"
#include "nightrig/core/Platform.h"
#include "nightrig/pedals/HybridFx.h"
#include "nightrig/pedals/RotarySpeaker.h"
#include <array>
#include <atomic>
#include <string>
#include <utility>
#include <vector>

namespace nightrig::keysfx {

class NightrigKeysFx final : public Module {
public:
    static constexpr const char* kModuleId = "nightrig.keysfx";
    static constexpr int kStateVersion = 1;
    static constexpr int kChunk = 32;        // controls are re-evaluated this often (samples)

    NightrigKeysFx();

    std::string moduleId() const override { return kModuleId; }
    std::string displayName() const override { return "Nightrig Keys FX"; }
    int stateVersion() const override { return kStateVersion; }
    ParameterStore& params() noexcept override { return params_; }

    void prepare(double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() noexcept override;
    void process(ProcessContext& ctx) noexcept override;
    /** The same in every quality mode: the longest path sets it, so switching never shifts the track. */
    int latencySamples() const noexcept override { return latency_; }
    double tailSeconds() const noexcept override;

    float inputPeak() noexcept { return inPeak_.exchange(0.0f); }   // UI meters: peak since the last call
    float outputPeak() noexcept { return outPeak_.exchange(0.0f); }
    float hornAngle() const noexcept { return hornAngle_.load(std::memory_order_relaxed); } // turns, for the UI
    float drumAngle() const noexcept { return drumAngle_.load(std::memory_order_relaxed); }
    double sampleRate() const noexcept { return sr_; }

    static std::vector<ParamSpec> makeSpecs();
    static const char* voiceKnobId(int knob) noexcept;
    /** Complete starting point for one keyboard: every sound setting except trims and quality. */
    static std::vector<std::pair<std::string, float>> starterSettings(int keyboard);

private:
    struct Index {
        int keyboard, inGain, outGain, quality, bypass, delta, match, compOn, compSustain, compLevel, wahOn, wahMode, wahPosition, wahSense,
            driveOn, driveType, driveGain, driveTone, driveLevel, modOn, modType, modRate, modDepth, modMix,
            rotaryOn, rotarySpeed, rotaryBalance, rotaryAccel, rotaryDistance, rotarySpread,
            delayOn, delayTime, delayFeedback, delayTone, delayMix, delayMode, reverbOn, reverbType, reverbDecay, reverbTone, reverbMix,
            layerOn, layerType, layerSwell, layerRelease, layerTone, layerLevel, layerDirect, lofiOn, lofiBits, lofiRate, lofiMix, chopOn, chopType, chopRate, chopShape, chopMix;
        std::array<int, kNumVoiceKnobs> voice;
    };
    void processChunk(float* const* ch, int nch, int n) noexcept;
    void processDrive(double* const* x, int nch, int n) noexcept;
    void startDrive() noexcept;

    ParameterStore params_;
    Index idx_{};
    double sr_ = 48000.0;
    int maxBlock_ = 0, channels_ = 0, latency_ = 0;

    LinearSmoother inGain_, outGain_;
    KeyVoice voice_;
    std::array<pedals::Compressor, 2> comp_;
    std::array<pedals::Wah, 2> wah_;

    // Drive: runs oversampled only while it is heard; the direct path is delayed to match.
    std::array<Oversampler, 2> over_;
    std::array<pedals::DrivePedal, 2> drive_;
    std::array<pedals::DelayLine, 2> direct_, align_;
    LinearSmoother driveMix_;
    int factor_ = 0, driveWarmUp_ = 0;
    bool driveRunning_ = false;

    pedals::NoteLayer layer_;
    pedals::LoFi lofi_;
    pedals::Chopper chop_;
    pedals::Beat beat_;                      // at the start of the current chunk
    pedals::Modulation mod_;
    pedals::RotarySpeaker rotary_;
    pedals::Delay delay_;
    pedals::Reverb reverb_;
    OutputStage output_;
    std::atomic<bool> delayRinging_{ false }, reverbRinging_{ false }; // switched off but still audible
    std::atomic<float> inPeak_{ 0.0f }, outPeak_{ 0.0f }, hornAngle_{ 0.0f }, drumAngle_{ 0.0f };
};

} // namespace nightrig::keysfx
