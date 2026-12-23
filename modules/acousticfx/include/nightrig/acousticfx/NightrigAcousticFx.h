// Nightrig Acoustic FX — effects for acoustic and orchestral instruments: plucked and bowed strings,
// brass, woodwinds, accordion, harmonica and cimbalom. It processes an existing track; it takes no MIDI.
#pragma once
#include "AcousticVoice.h"
#include "BodyFx.h"
#include "EnsembleFx.h"
#include "nightrig/core/Module.h"
#include "nightrig/core/OutputStage.h"
#include "nightrig/core/Platform.h"
#include "nightrig/pedals/DriveSection.h"
#include "nightrig/pedals/HybridFx.h"
#include <atomic>
#include <string>
#include <utility>
#include <vector>

namespace nightrig::acousticfx {

class NightrigAcousticFx final : public Module {
public:
    static constexpr const char* kModuleId = "nightrig.acousticfx";
    static constexpr int kStateVersion = 1;
    static constexpr int kChunk = pedals::DriveSection::kChunk; // controls are re-evaluated this often (samples)

    NightrigAcousticFx();

    std::string moduleId() const override { return kModuleId; }
    std::string displayName() const override { return "Nightrig Acoustic FX"; }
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
    float tamedDb() const noexcept { return tamed_.load(std::memory_order_relaxed); }     // noise taken away now
    float muteClosed() const noexcept { return muted_.load(std::memory_order_relaxed); }  // 1 = shut
    double sampleRate() const noexcept { return sr_; }

    static std::vector<ParamSpec> makeSpecs();
    static const char* voiceKnobId(int knob) noexcept;
    /** Complete starting point for one instrument: every sound setting except trims and quality. */
    static std::vector<std::pair<std::string, float>> starterSettings(int instrument);

private:
    struct Index {
        int instrument, inGain, outGain, quality, bypass, delta, match, compOn, compSustain, compLevel, compMix, swellOn, swellTime, swellMix,
            bodyOn, bodyType, bodySize, bodyRing, bodyMix, muteOn, muteType, muteClose, muteMotion, muteLevel,
            driveOn, driveType, driveGain, driveTone, driveLevel, driveMix, harmonyOn, harmonyType, harmonyDetune, harmonyTone, harmonyLevel, harmonyDirect,
            stringsOn, stringsType, stringsKey, stringsDecay, stringsTone, stringsLevel, ensembleOn, ensembleType, ensemblePlayers, ensembleDetune, ensembleWidth, ensembleMix,
            modOn, modType, modRate, modDepth, modMix, delayOn, delayTime, delaySync, delayFeedback, delayTone, delayMix, delayMode,
            reverbOn, reverbType, reverbDecay, reverbTone, reverbMix;
        std::array<int, kNumVoiceKnobs> voice;
    };
    void processChunk(float* const* ch, int nch, int n, double bpm) noexcept;
    double delaySeconds(double bpm) const noexcept;
    pedals::DriveSection::Settings driveSettings() const noexcept;

    ParameterStore params_;
    Index idx_{};
    double sr_ = 48000.0;
    int maxBlock_ = 0, channels_ = 0;

    LinearSmoother inGain_, outGain_, compMix_;
    AcousticVoice voice_;
    std::array<pedals::Compressor, 2> comp_;
    Swell swell_;
    BodyResonator body_;
    Mute mute_;
    pedals::DriveSection drive_;
    Harmony harmony_;
    SympatheticStrings strings_;
    Ensemble ensemble_;
    pedals::Modulation mod_;
    pedals::Delay delay_;
    pedals::Reverb reverb_;
    OutputStage output_;
    std::atomic<double> bpm_{ 0.0 };         // last host tempo, for the tail
    std::atomic<bool> delayRinging_{ false }, reverbRinging_{ false }; // switched off but still audible
    std::atomic<float> inPeak_{ 0.0f }, outPeak_{ 0.0f }, tamed_{ 0.0f }, muted_{ 0.0f };
};

} // namespace nightrig::acousticfx
