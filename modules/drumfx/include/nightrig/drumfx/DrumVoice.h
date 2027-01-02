// What shapes the drum itself: gate, body, attack, sustain and tone, voiced per kind of drum,
// and a bus compressor. See docs/dsp/nightrig-drumfx.md.
#pragma once
#include "nightrig/core/Smoother.h"
#include "nightrig/pedals/FrontPedals.h"
#include <array>
#include <utility>
#include <vector>

namespace nightrig::drumfx {

constexpr int kNumDrums = 8, kNumVoiceKnobs = 6;
constexpr int kNumDrumDrives = 4;

/** One kind of drum track as data. */
struct DrumModel {
    const char* name;            // generic
    const char* blurb;           // one line for the UI
    double toneHz;               // corner of the gentle high shelf
    double keyLowHz, keyHighHz;  // the gate listens to this band only
    std::vector<std::pair<const char*, float>> starter; // settings that differ from "everything off"
};
const std::array<DrumModel, kNumDrums>& drums() noexcept;
/** Saturation stages for drums; run by pedals::DrivePedal. */
const std::array<pedals::DriveModel, kNumDrumDrives>& drumDriveModels() noexcept;

/** Noise gate with a band-limited detector, hysteresis and hold. Both sides share one gain. */
class DrumGate {
public:
    struct Settings { double thresholdDb = -36.0, holdMs = 60.0, releaseMs = 120.0, rangeDb = 60.0; };
    void prepare(double sampleRate) noexcept;
    void reset(bool on) noexcept;
    void process(double* const* ch, int nch, int n, bool on, int drum, const Settings& s) noexcept;
    double gain() const noexcept { return gain_; }
private:
    double sr_ = 48000.0, env_ = 0.0, envDown_ = 0.0, openRate_ = 0.0, gain_ = 1.0;
    int hold_ = 0;
    bool open_ = false;
    LinearSmoother mix_;
    std::array<std::array<double, 4>, 2> key_{}; // two high-pass and two low-pass poles per side
};

/** Body around a tunable centre, attack, sustain, tone and width. Knobs at 5 leave the sound untouched. */
class DrumVoice {
public:
    struct Knobs { double tuneHz = 100.0, body = 5.0, attack = 5.0, sustain = 5.0, tone = 5.0, width = 5.0; };
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;
    void process(double* const* ch, int nch, int n, int drum, const Knobs& k) noexcept;
private:
    double sr_ = 48000.0;
    bool snap_ = true;               // first block after a reset: no ramps
    LinearSmoother body_, tone_, attack_, sustain_, width_; // gain - 1 (attack, sustain: dB)
    LogSmoother tuneHz_, toneHz_;
    double g_ = 0.0, shelfA_ = 0.0;
    std::array<std::array<double, 2>, 2> band_{};
    std::array<double, 2> shelf_{};
    double fast_ = 0.0, slow_ = 0.0, shortTail_ = 0.0, longTail_ = 0.0, lift_ = 0.0, hang_ = 0.0;
    double fastUp_ = 0.0, fastDown_ = 0.0, slowUp_ = 0.0, slowDown_ = 0.0, tailUp_ = 0.0, shortDown_ = 0.0, longDown_ = 0.0, liftRate_ = 0.0, hangRate_ = 0.0, dropRate_ = 0.0;
};

/** Linked 6:1 compressor with parallel mix and automatic make-up. */
class BusCompressor {
public:
    struct Settings { double squash = 4.0, attackMs = 12.0, releaseMs = 120.0, mix = 1.0, level = 5.0; }; // mix 0..1, others as on the panel
    void prepare(double sampleRate) noexcept;
    void reset(bool on) noexcept;
    void process(double* const* ch, int nch, int n, bool on, const Settings& s) noexcept;
    double reductionDb() const noexcept { return reduction_; }
private:
    double sr_ = 48000.0, peak_ = 0.0, peakDown_ = 0.0, reduction_ = 0.0, keyA_ = 0.0;
    std::array<double, 2> keyLow_{};
    bool snap_ = true;
    LinearSmoother active_, squash_, mix_, level_;
};

} // namespace nightrig::drumfx
