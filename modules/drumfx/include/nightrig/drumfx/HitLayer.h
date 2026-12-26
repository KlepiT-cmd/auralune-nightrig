// Hears the hits of a drum track and answers them: a synthesised drum under each hit,
// and the gate that cuts a reverb short. See docs/dsp/nightrig-drumfx.md.
#pragma once
#include "nightrig/core/Smoother.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace nightrig::drumfx {

enum class HitFocus : int { All = 0, Kick, Snare, kCount };

/** Finds onsets in a mono signal. Kick and Snare focus wait a few milliseconds to tell the drums of a full kit apart. */
class HitDetector {
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;
    /** Returns true on the sample a hit is recognised. thresholdDb: quieter hits are ignored. */
    bool process(double x, HitFocus focus, double threshold) noexcept;
    /** Peak level of the running hit; still rising in its first milliseconds. */
    double strength() const noexcept { return strength_; }
private:
    enum Band : size_t { All = 0, Body, Noise, kBands };     // whole signal, 150..600 Hz, 1..5 kHz
    /** What a hit sounded like in a window of 3 ms. */
    struct Reading { double all = 0.0, deep = 0.0, low = 0.0, body = 0.0, noise = 0.0, swing = 0.0, hz = 0.0; };
    void listen(double deep, const std::array<double, kBands>& band) noexcept;
    Reading reading() const noexcept;
    enum class Verdict { No, Yes, Later };
    static Verdict judge(HitFocus focus, const Reading& now, const Reading* before) noexcept;
    std::array<double, 5> cut_{};
    std::array<double, 10> z_{};
    double up_ = 0.0, down_ = 0.0, follow_ = 0.0, settle_ = 0.0, forget_ = 0.0, turn_ = 0.0;
    std::array<double, kBands> level_{}, before_{}, lately_{}; // level now, a few milliseconds ago, highest of the last 0.1 s
    std::array<double, 512> past_{}, fresh_{};               // below 600 Hz: the latest samples, and the same without the drum before
    unsigned at_ = 0;
    double deepEnergy_ = 0.0, deepSpeed_ = 0.0, noiseEnergy_ = 0.0; // running energies; Speed: of the slope
    double ringX_ = 0.0, ringY_ = 0.0, ringCos_ = 1.0, ringSin_ = 0.0; // how the drum before would go on without the new hit
    struct Sums { double all = 0.0, deep = 0.0, low = 0.0, body = 0.0, noise = 0.0, swing = 0.0, swingFast = 0.0; } sums_;
    std::array<double, 4> split_{};
    double lowCut_ = 0.0, low_ = 0.0, body_ = 0.0, noiseBefore_ = 0.0, swingBefore_ = 0.0, strength_ = 0.0, peak_ = 0.0;
    Reading first_;
    int back_ = 1, step_ = 1, age_ = -1, quiet_ = 0, track_ = 0, window_ = 1, skip_ = 0, later_ = 0, rest_ = 0, watch_ = 0;
};

enum class HitSound : int { SubBoom = 0, KickPunch, SnareCrack, Clap, LongBass, ElectroTom, kCount };

/** Plays a synthesised drum on every hit, as loud as the hit. */
class HitLayer {
public:
    struct Settings { int sound = 0, focus = 0; double sense = 6.0, tune = 0.0, decayMs = 300.0, level = 5.0, direct = 1.0; }; // tune in semitones, direct = gain left to the track
    void prepare(double sampleRate) noexcept;
    void reset(bool on) noexcept;
    /** Listens to key (mono) and adds the layer to ch. */
    void process(const double* key, float* const* ch, int nch, int n, bool on, const Settings& s) noexcept;
    /** How long the voices that are playing now still sound. */
    double ringSeconds() const noexcept;
    int hits() const noexcept { return hits_; }
private:
    struct Voice {
        int sound = 0;
        bool active = false;
        double time = 0.0, phase = 0.0, phase2 = 0.0, hz = 50.0, decay = 0.3, gain = 0.0, fade = 1.0;
        double low = 0.0, high = 0.0, high2 = 0.0;
    };
    static double lengthOf(const Voice& v) noexcept { return std::max(0.05, v.decay * 4.0 / 3.0); } // -80 dB; decay is the time to -60 dB
    double render(Voice& v) noexcept;
    double noise() noexcept { seed_ = seed_ * 1664525u + 1013904223u; return static_cast<double>(seed_ >> 8) / 8388608.0 - 1.0; }
    double sr_ = 48000.0, gainRate_ = 0.0, clapHigh_ = 0.0, clapLow_ = 0.0, crackHigh_ = 0.0;
    uint32_t seed_ = 1;
    int next_ = 0, hits_ = 0;
    bool snap_ = true;
    HitDetector detector_;
    std::array<Voice, 3> voices_;
    LinearSmoother active_, level_, direct_;
};

/** Gain for the reverb: open on a hit, held, then shut quickly. Small hits between big ones do not reopen it. */
class ReverbGate {
public:
    void prepare(double sampleRate) noexcept;
    void reset(bool gated) noexcept;
    void process(const double* key, float* gain, int n, bool gated, double holdMs) noexcept;
private:
    double sr_ = 48000.0, recent_ = 0.0, recentDown_ = 0.0, position_ = 0.0;
    int hold_ = 0, track_ = 0;
    HitDetector detector_;
    LinearSmoother gated_;
};

} // namespace nightrig::drumfx
