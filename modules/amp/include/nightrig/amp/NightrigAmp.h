// Nightrig Amp — guitar amplifier heads, cabinets and microphones (CLAUDE.md §4.2).
#pragma once

#include "CabModel.h"
#include "HeadEngine.h"
#include "nightrig/core/Module.h"
#include "nightrig/core/OutputStage.h"
#include "nightrig/core/Platform.h"
#include "nightrig/core/Smoother.h"
#include "nightrig/core/ZeroLatencyConvolver.h"
#include "nightrig/pedals/SpacePedals.h"

#include <array>
#include <atomic>
#include <mutex>
#include <vector>

namespace nightrig::amp {

constexpr int kCabBlock = 128;
constexpr int kControlInterval = 32;         // pots are re-evaluated this often (samples)

using nightrig::oversamplingFactor;

class NightrigAmp final : public Module {
public:
    static constexpr const char* kModuleId = "nightrig.amp";
    static constexpr int kStateVersion = 1;
    static constexpr int kCabMatched = 0, kCabUser = kNumCabs + 1;

    NightrigAmp();

    std::string moduleId() const override { return kModuleId; }
    std::string displayName() const override { return "Nightrig Amp"; }
    int stateVersion() const override { return kStateVersion; }
    ParameterStore& params() noexcept override { return params_; }

    void prepare(double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() noexcept override;
    void process(ProcessContext& ctx) noexcept override;
    int latencySamples() const noexcept override { return latency_.load(std::memory_order_acquire); }
    double tailSeconds() const noexcept override;
    bool updateNonRealtime() override;

    static constexpr double kMinIrRate = 8000.0, kMaxIrRate = 384000.0, kMaxIrSeconds = 2.0;
    static constexpr int kMaxIrChannels = 8;
    /** Non-RT: provide the impulse response used by the "User IR" cabinet; empty removes it.
        False for a silent one or an impossible sample rate: the current one stays. */
    bool setUserIr(std::vector<float> samples, double sampleRate);
    /** The channel of an impulse response file to use. Not the sum: spaced microphones would cancel. */
    static int loudestChannel(const float* const* ch, int numChannels, int n) noexcept;
    /** Designing a cabinet takes milliseconds: a moving microphone is followed ten times a second. */
    double updateIntervalSeconds() const noexcept override { return 0.1; }
    bool hasUserIr() const;

    /** The cabinet in use after resolving "Matched" (UI). */
    int resolvedCab() const noexcept;
    float inputPeak() noexcept { return inPeak_.exchange(0.0f); }   // UI meters: peak since the last call
    float outputPeak() noexcept { return outPeak_.exchange(0.0f); }
    double sampleRate() const noexcept { return sr_; }

    static std::vector<ParamSpec> makeSpecs();
    static const char* knobId(int knob) noexcept;

private:
    struct Index {
        int head, mode, bright, sag, bias, inGain, inSource, gate, cabOn, cab, mic, micPos, micDist, room, outGain,
            quality, bypass, delta, match;
        int compOn, compSustain, compLevel, wahOn, wahMode, wahPosition, wahSense, driveOn, driveType, driveGain, driveTone, driveLevel,
            modOn, modType, modRate, modDepth, modMix, delayOn, delayTime, delayFeedback, delayTone, delayMix, delayMode,
            reverbOn, reverbType, reverbDecay, reverbTone, reverbMix;
        std::array<int, kNumKnobs> knobs;
    };
    void processChunk(float* const* ch, int nch, int n) noexcept;
    void updateSelection(int n) noexcept; // n: samples in this control step
    DriveSettings driveSettings() const noexcept;
    void processSpace(float* const* ch, int nch, int n) noexcept;
    void consumeKernels() noexcept;
    float gateGain(float level) noexcept;

    ParameterStore params_;
    Index idx_{};
    double sr_ = 48000.0;
    int maxBlock_ = 0, channels_ = 0;

    HeadEngine engine_;
    int factor_ = 0, source_ = 0;
    int warmUp_ = 0;                     // samples left before a switched head fades in
    std::array<LinearSmoother, kNumKnobs> knobs_;
    LinearSmoother inGain_, outGain_, sag_, bias_, bright_, cabMix_, switchFade_;
    OutputStage output_;
    std::vector<double> in_, driven_;
    std::vector<float> mono_;
    std::array<std::vector<float>, 2> wet_;

    // Pedalboard: compressor and wah before the head (the drive sits in engine_), the rest after the cabinet
    pedals::Compressor comp_;
    pedals::Wah wah_;
    pedals::Modulation mod_;
    pedals::Delay delay_;
    pedals::Reverb reverb_;
    std::atomic<bool> delayRinging_{ false }, reverbRinging_{ false }; // switched off but still audible

    // Noise gate
    float gateEnv_ = 0.0f, gateGain_ = 1.0f, gateRelease_ = 0.0f, gateOpenRate_ = 0.0f, gateCloseRate_ = 0.0f;
    int gateHold_ = 0;

    // Cabinet: three kernel sets handed over lock-free (active / fading / free).
    std::array<ZeroLatencyConvolver, 2> conv_;
    std::array<std::array<SplitKernel, 2>, 3> slots_;
    std::atomic<int> pendingSet_{ -1 }, activeSet_{ -1 }, prevSet_{ -1 };
    CabDesigner designer_;
    std::vector<float> ir_;
    std::array<float, 6> designed_{};
    bool designValid_ = false;
    mutable std::mutex userMutex_;       // non-RT threads only
    std::vector<float> userIr_;
    double userRate_ = 0.0;
    std::atomic<uint32_t> userRevision_{ 0 };

    std::atomic<int> latency_{ 0 };
    std::atomic<float> inPeak_{ 0.0f }, outPeak_{ 0.0f };
};

} // namespace nightrig::amp
