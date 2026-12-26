// Stereo effects behind the amplifier or any other instrument: modulation,
// delay and reverb. See docs/dsp/nightrig-pedals.md.
#pragma once
#include "nightrig/core/Smoother.h"
#include "nightrig/core/Waveshaper.h"
#include <array>
#include <vector>

namespace nightrig::pedals {

/** Power-of-two ring buffer with cubic fractional reads. */
class DelayLine {
public:
    void prepare(int maxDelay);
    void clear() noexcept;
    /** Clear up to count more samples; true once the whole line is silent. Spreads the work over many blocks. */
    bool clearSome(int count) noexcept;
    void push(float x) noexcept { pos_ = (pos_ + 1) & mask_; data_[static_cast<size_t>(pos_)] = x; cleared_ = 0; }
    /** delay >= 1; 1 = the newest sample minus one. */
    float read(double delay) const noexcept;
    float at(int delay) const noexcept { return data_[static_cast<size_t>((pos_ - delay) & mask_)]; }
private:
    std::vector<float> data_{ std::vector<float>(4, 0.0f) };
    int mask_ = 3, pos_ = 0, cleared_ = 0;
};

enum class ModType : int { Chorus = 0, Flanger, Phaser, Tremolo, StereoTremolo, ScannerVibrato, kCount };

class Modulation {
public:
    void prepare(double sampleRate);
    void reset(bool on, int type) noexcept;
    /** rate in Hz, depth and mix 0..1. */
    void process(float* const* ch, int nch, int n, bool on, int type, double rate, double depth, double mix) noexcept;
private:
    static constexpr int kStages = 6;
    void clear() noexcept;
    bool snap_ = true;               // first block after a reset: no ramps
    double sr_ = 48000.0, phase_ = 0.0;
    int type_ = 0, warmUp_ = 0;      // samples before a freshly started effect fades in
    LinearSmoother active_, depth_, mix_;
    std::array<DelayLine, 2> lines_;
    std::array<std::array<double, kStages>, 2> ap_{};
    std::array<double, 2> feedback_{};
};

/** Effects below expect short blocks (about 32 samples): slow controls are ramped once per call.

    Echo with filtered, gently saturating repeats. Switching it off lets the repeats ring out. */
class Delay {
public:
    static constexpr double kMaxSeconds = 1.5;
    void prepare(double sampleRate);
    void reset(bool on, double seconds) noexcept;
    /** feedback, tone and mix 0..1. gate: gain for the audible repeats, one per sample; nullptr = open. */
    void process(float* const* ch, int nch, int n, bool on, double seconds, double feedback, double tone, double mix, bool pingPong, const float* gate = nullptr) noexcept;
    bool ringing() const noexcept { return tail_ > 0.0; }
private:
    void clear() noexcept;
    bool snap_ = true;               // first block after a reset: no ramps
    double sr_ = 48000.0, time_ = 0.0, glide_ = 0.0, hpA_ = 0.0;
    double tail_ = 0.0, ring_ = 0.0; // samples left before the unit goes idle, and the full ring-out length
    double lpA_ = 0.0;
    LinearSmoother send_, dry_, wet_, feedback_, cross_, tone_;
    std::array<AntialiasedClipper, 2> tape_;
    std::array<DelayLine, 2> lines_;
    std::array<double, 2> low_{}, high_{};
};

constexpr double kMaxTailSeconds = 30.0; // longest tail a module reports: hosts wait and bounce this long
/** Time until the repeats have fallen by 60 dB. feedback 0..1 as given to Delay. */
double repeatSeconds(double seconds, double feedback) noexcept;

enum class ReverbType : int { Spring = 0, Room, Plate, Hall, kCount };

/** Eight-line feedback delay network; the spring adds a dispersive all-pass chain. */
class Reverb {
public:
    void prepare(double sampleRate);
    void reset(bool on, int type) noexcept;
    /** decay = RT60 in seconds, tone and mix 0..1. gate: gain for the reverb alone, one per sample; nullptr = open. */
    void process(float* const* ch, int nch, int n, bool on, int type, double decay, double tone, double mix, const float* gate = nullptr) noexcept;
    bool ringing() const noexcept { return tail_ > 0.0; }
private:
    static constexpr int kLines = 8, kDiffusers = 4, kSpring = 96;
    void select(int type) noexcept;
    bool snap_ = true;               // first block after a reset: no ramps
    double sr_ = 48000.0, phase_ = 0.0, tail_ = 0.0, ring_ = 0.0;
    int type_ = 0, preDelay_ = 1, stretch_ = 1, springPos_ = 0;
    LinearSmoother send_, dry_, wet_, active_, logDecay_, tone_;
    double damping_ = 0.0, gain_ = 0.0;   // reached at the end of the last block; ramped inside each block
    std::array<double, kLines> loss_{};
    bool jump_ = true;                    // the line lengths changed: start from fresh values
    DelayLine pre_;
    std::array<DelayLine, kDiffusers> diffusers_;
    std::array<DelayLine, kLines> lines_;
    std::array<double, kDiffusers> diffLength_{};
    std::array<double, kLines> length_{}, damp_{};
    std::vector<double> springState_;
    double springLow_ = 0.0, springLow2_ = 0.0, inHigh_ = 0.0;
};

} // namespace nightrig::pedals
