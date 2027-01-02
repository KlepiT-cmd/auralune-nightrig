// Effects that follow a bass line: octaver, synth and envelope filter. Mono, one note at a time.
// See docs/dsp/nightrig-bass.md.
#pragma once
#include "nightrig/core/Biquad.h"
#include "nightrig/core/Smoother.h"
#include "nightrig/core/Waveshaper.h"
#include <array>

namespace nightrig::pedals {

/** Finds the note being played (28 to 400 Hz) and isolates its fundamental, so that other
    octaves can be derived from its phase. Listens in steps of about 5 ms. */
class NoteFollower {
public:
    static constexpr double kLowest = 28.0, kHighest = 400.0;
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;
    /** One sample. Afterwards phase() and level() describe the fundamental. */
    void push(double x) noexcept;
    double frequency() const noexcept { return target_; }           // last note heard
    double phase() const noexcept { return phase_; }                // in cycles, 0..2: the second cycle belongs to the octave below
    double level() const noexcept { return level_ * voiced_; }      // loudness of the note as an amplitude, fades when none is heard
    double increment() const noexcept { return now_ / sr_; }        // cycles per sample
private:
    static constexpr int kHistory = 256, kWindow = 128, kMaxLag = 112;
    struct Svf { double s1 = 0.0, s2 = 0.0; };
    void detect() noexcept;
    double sr_ = 48000.0, slowRate_ = 3000.0;
    int decimate_ = 16, count_ = 0, pos_ = 0, since_ = 0;
    std::array<Biquad, 2> anti_;
    std::array<double, kHistory> history_{};
    double target_ = 80.0, now_ = 80.0, glide_ = 0.0;
    double g_[2] = {}, phase_ = 0.0, level_ = 0.0, voiced_ = 0.0, power_ = 0.0, rise_ = 0.0, fall_ = 0.0, average_ = 0.0, pull_ = 0.0;
    bool hears_ = false;
    std::array<Svf, 3> bands_{};
};

/** One octave down and one up, both built from the fundamental. */
class Octaver {
public:
    void prepare(double sampleRate) noexcept;
    void reset(bool on) noexcept;
    /** All knobs 0..10; dry 10 = unchanged. note must have been pushed for the same samples: see NightrigBass. */
    void process(double* x, const double* phase, const double* level, int n, bool on, double sub, double up, double dry, double tone) noexcept;
private:
    LinearSmoother active_, sub_, up_, dry_, tone_;
    AntialiasedClipper shape_;
    double low_ = 0.0, lowRate_ = 0.0, high_ = 0.0, highRate_ = 0.0;
    bool snap_ = true;
};

enum class SynthType : int { Saw = 0, Square, SubSaw, Fat, kCount };

/** An oscillator locked to the note, through a resonant low-pass that opens with the playing. */
class BassSynth {
public:
    void prepare(double sampleRate) noexcept;
    void reset(bool on, int type) noexcept;
    /** key: what the player plays; cutoff in Hz, sense, resonance and mix 0..10. */
    void process(double* x, const double* key, const double* phase, const double* level, const double* increment, int n, bool on, int type,
                 double cutoff, double sense, double resonance, double mix) noexcept;
private:
    double sr_ = 48000.0, osc_ = 0.0, env_ = 0.0, attack_ = 0.0, release_ = 0.0, s1_ = 0.0, s2_ = 0.0, pull_ = 0.0;
    int type_ = 0;
    LinearSmoother active_, cutoff_, sense_, resonance_, mix_;
    bool snap_ = true;
};

enum class FilterFxType : int { LowUp = 0, BandUp, LowDown, kCount };

/** Envelope filter that keeps the bottom end. */
class EnvelopeFilter {
public:
    void prepare(double sampleRate) noexcept;
    void reset(bool on, int type) noexcept;
    /** hz: resting frequency; sense, resonance and mix 0..10. */
    void process(double* x, const double* key, int n, bool on, int type, double hz, double sense, double resonance, double mix) noexcept;
private:
    double sr_ = 48000.0, env_ = 0.0, attack_ = 0.0, release_ = 0.0, s1_ = 0.0, s2_ = 0.0;
    int type_ = 0;
    LinearSmoother active_, hz_, sense_, resonance_, mix_;
    bool snap_ = true;
};

/** Takes the low end out before an effect and puts it back after it. */
class LowSplit {
public:
    void prepare(double sampleRate) noexcept { sr_ = sampleRate; keep_.prepare(sampleRate, 0.030); }
    void reset() noexcept { z_ = {}; snap_ = true; }
    /** Up to 32 samples. hz = 0: everything goes through the effect. */
    void split(float* const* ch, int nch, int n, double hz) noexcept;
    void join(float* const* ch, int nch, int n) const noexcept;
private:
    static constexpr int kChunk = 32;
    double sr_ = 48000.0;
    BiquadCoeffs high_;
    LinearSmoother keep_;
    bool snap_ = true;
    std::array<std::array<double, 2>, 2> z_{};
    std::array<std::array<float, kChunk>, 2> low_{};
};

} // namespace nightrig::pedals
