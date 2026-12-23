// Nightrig EQ — Phase 0 reference module (CLAUDE.md §4.1, §9).
// 8 bands, dynamic EQ per band, linear-phase mode, mid/side placement,
// external sidechain for dynamic bands, spectrum analyser, masking hints.
#pragma once

#include "nightrig/core/Analysis.h"
#include "nightrig/core/Biquad.h"
#include "nightrig/core/Convolver.h"
#include "nightrig/core/Dynamics.h"
#include "nightrig/core/Module.h"
#include "nightrig/core/OutputStage.h"
#include "nightrig/core/Smoother.h"

#include <array>
#include <atomic>
#include <vector>

namespace nightrig::eq {

constexpr int kNumBands = 8;
constexpr int kMaxStages = 4;          // 48 dB/oct cuts
constexpr int kMaxChannels = 2;        // mono or stereo main bus
constexpr int kLinearBlock = 256;      // convolver partition size
constexpr int kMaxKernel = 8192;       // Ultra

enum class Phase : int { Minimum = 0, Linear = 1 };
enum class Placement : int { Stereo = 0, Mid = 1, Side = 2 };
enum class DetectorSource : int { Internal = 0, External = 1 };

/** FIR length used in linear-phase mode for each quality mode. */
int linearKernelLength(QualityMode q) noexcept;
/** Coefficient update interval (samples) in minimum-phase mode. */
int coefficientInterval(QualityMode q) noexcept;

class NightrigEq final : public Module {
public:
    static constexpr const char* kModuleId = "nightrig.eq";
    static constexpr int kStateVersion = 1;

    NightrigEq();

    std::string moduleId() const override { return kModuleId; }
    std::string displayName() const override { return "Nightrig EQ"; }
    int stateVersion() const override { return kStateVersion; }
    std::vector<Migration> migrations() const override { return {}; } // v1 is the first released format

    ParameterStore& params() noexcept override { return params_; }

    void prepare(double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() noexcept override;
    void process(ProcessContext& ctx) noexcept override;

    int latencySamples() const noexcept override { return latency_.load(std::memory_order_acquire); }
    double tailSeconds() const noexcept override;
    bool supportsSidechain() const noexcept override { return true; }
    bool updateNonRealtime() override;
    double updateIntervalSeconds() const noexcept override { return 0.04; }

    /** UI helpers (message thread). */
    double responseDb(double freqHz, int channel) const;     // static curve, channel 0 = stereo/mid, 1 = side
    float dynamicGainDb(int band) const noexcept { return uiDynDb_[static_cast<size_t>(band)].load(std::memory_order_relaxed); }
    SpectrumAnalyser& analyser() noexcept { return analyser_; }
    Phase activePhase() const noexcept { return static_cast<Phase>(activePhaseAtomic_.load()); }
    float loudnessMatchDb() const noexcept { return output_.matchGainDb(); }
    double sampleRate() const noexcept { return sr_; }

    static std::vector<ParamSpec> makeSpecs();

    /** Parameter indices (resolved once from the stable string ids). */
    struct BandIdx { int on, type, freq, gain, q, slope, place, dyn, thr, range, ratio, att, rel, src; };
    const BandIdx& bandIndex(int b) const noexcept { return bandIdx_[static_cast<size_t>(b)]; }
    int idxOutGain = -1, idxPhase = -1, idxQuality = -1, idxBypass = -1, idxDelta = -1, idxMatch = -1, idxAnalyser = -1;

private:
    struct Band {
        LogSmoother freq, q;
        LinearSmoother gain, mix;
        FilterType type = FilterType::Bell;
        int slope = 0;
        Placement place = Placement::Stereo;
        std::array<std::array<Biquad, kMaxStages>, kMaxChannels> filters{};
        Biquad detector;
        EnvelopeFollower env;
        float dynDb = 0.0f;
    };

    struct BandDesign { FilterType type; int stages; std::array<BiquadCoeffs, kMaxStages> c; Placement place; };

    void processChunk(float* const* ch, int nch, int n, const float* const* sc, int nsc) noexcept;
    void processBand(int b, float* const* ch, int nch, int n, const float* const* sc, int nsc) noexcept;
    bool bandAffects(Placement p, int channel, int nch) const noexcept;
    BandDesign designBand(int b, float freq, float gainDb, float q, FilterType type, int slope) const noexcept;
    BandDesign designBandFromParams(int b) const noexcept;
    void consumeKernelAndSwitch() noexcept;
    void installKernel(int set, bool crossfade) noexcept;
    void startLengthTransition(int set) noexcept;
    void abortLengthTransition() noexcept;
    void finishLengthTransition() noexcept;
    void designKernel(int channel, int length, KernelSpectra& slot);

    ParameterStore params_;
    std::array<BandIdx, kNumBands> bandIdx_{};

    double sr_ = 48000.0;
    int maxBlock_ = 0, channels_ = 0;
    std::array<Band, kNumBands> bands_{};
    LinearSmoother outGain_, switchFade_;
    OutputStage output_;
    SpectrumAnalyser analyser_;
    std::vector<float> scratch_, detect_;
    std::array<std::atomic<float>, kNumBands> uiDynDb_{};

    // Linear-phase engine: 2 convolver banks (active / warming for a quality
    // change) and 4 kernel sets (active / fading / warming / free) x channels.
    std::array<std::array<PartitionedConvolver, kMaxChannels>, 2> convs_;
    int cur_ = 0; // active convolver bank (audio thread only)
    PartitionedConvolver& conv(int c) noexcept { return convs_[static_cast<size_t>(cur_)][static_cast<size_t>(c)]; }
    std::array<std::array<KernelSpectra, kMaxChannels>, 4> slots_;
    std::atomic<int> pendingSet_{-1}, activeSet_{-1}, prevSet_{-1}, warmSet_{-1};

    // Quality change in linear phase (NR-01): the new kernel warms up in the
    // spare bank until its output is valid, then wet and dry crossfade from
    // the old latency to the new one. Audio thread only.
    enum class LengthXfade { Idle, Warming, Fading };
    LengthXfade xstate_ = LengthXfade::Idle;
    int warmLen_ = 0, warmed_ = 0, xfadePos_ = 0, xfadeLen_ = 480;
    std::array<std::vector<float>, kMaxChannels> xbuf_;
    static constexpr uint32_t kNothingDesigned = 0xffffffffu;
    std::atomic<uint32_t> designedCounter_{ kNothingDesigned }; // reset() on another thread can ask for a new design
    std::array<FFT, 3> designFft_;
    std::vector<std::complex<float>> designBuf_;
    std::vector<float> designKernel_;

    Phase activePhase_ = Phase::Minimum;
    std::atomic<int> activePhaseAtomic_{0};
    std::atomic<int> latency_{0};
};

} // namespace nightrig::eq
