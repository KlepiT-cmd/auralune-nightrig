// More players and more strings from one: octaves and a twelve-string, strings that ring along,
// and a section around a soloist. See docs/dsp/nightrig-acousticfx.md.
#pragma once
#include "BodyFx.h"
#include "nightrig/core/Biquad.h"
#include "nightrig/pedals/SpacePedals.h"
#include <vector>

namespace nightrig::acousticfx {

/** Memory of the last 100 ms, also at about 6 kHz for finding the pitch period. */
class PitchLine {
public:
    void prepare(double sampleRate);
    void clear() noexcept;
    void push(double x) noexcept;
    double read(double delay) const noexcept { return static_cast<double>(full_.read(delay)); }
    /** Lag in samples, 14 to 30 ms, by which the sound at delay repeats itself best; direction +1 looks further back, -1 nearer. */
    double matchingLag(double delay, int direction) const noexcept;
    double sampleRate() const noexcept { return sr_; }
private:
    float coarse(int delay) const noexcept { return coarse_[static_cast<size_t>((pos_ - delay) & mask_)]; }
    double sr_ = 48000.0, sum_ = 0.0;
    int factor_ = 8, count_ = 0, pos_ = 0, mask_ = 0;
    pedals::DelayLine full_;
    std::vector<float> coarse_;
};

/** Reads a PitchLine faster or slower and splices whole periods, so chords and single notes stay smooth. */
class PitchHead {
public:
    void reset(const PitchLine& line, double startSeconds) noexcept;
    double next(const PitchLine& line, double ratio) noexcept;
private:
    double delay_ = 100.0, old_ = 100.0, fade_ = 1.0;
};

/** Splits a chord into about fifty narrow bands and turns the phase of each at half, one and a half or twice the
    speed. Every note of the chord moves by the same interval, without splices. */
class PolyShifter {
public:
    enum class Step : int { None = 0, Down, Unison, Fifth, Up }; // half, one, one and a half, twice the frequency
    static constexpr int kBands = 52;
    void prepare(double sampleRate) noexcept;
    void clear() noexcept;
    /** Writes one sample for each of the two voices. */
    void next(double x, Step a, Step b, double& outA, double& outB) noexcept;
private:
    using Bank = std::array<float, kBands>;
    void align() noexcept;
    double run(Step step) noexcept;
    int bands_ = 0, skip_ = 1, phase_ = 0, sinceAlign_ = 0;
    double sum_ = 0.0;
    std::array<std::array<double, 2>, 2> hold_{};               // last two results per voice, joined by a line above 48 kHz
    Bank coeff_{}, turnRe_{}, turnIm_{}, re1_{}, im1_{}, re2_{}, im2_{}, size_{}, rootRe_{}, rootIm_{}, sign_{}, wantSign_{};
    std::array<Bank, 4> postRe_{}, postIm_{};                   // brings neighbouring bands back in phase, per Step
    float signRate_ = 0.01f;
};

enum class HarmonyType : int { OctaveDown = 0, OctaveUp, TwoOctaves, TwelveString, Fifth, FifthAndOctave, kCount };

/** Adds transposed copies of the playing; the direct sound is never delayed. */
class Harmony {
public:
    struct Settings { double detune = 0.3, tone = 0.7, level = 0.5, direct = 1.0; }; // 0..1
    void prepare(double sampleRate);
    void reset(bool on, int type) noexcept;
    void process(float* const* ch, int nch, int n, bool on, int type, const Settings& s) noexcept;
private:
    void clear() noexcept;
    double sr_ = 48000.0;
    bool snap_ = true;
    SwitchFade fade_;
    LinearSmoother detune_, tone_, level_, direct_;
    std::array<Biquad, 2> guard_;       // keeps an octave up below half the sample rate
    PolyShifter shifter_;
    std::array<PitchLine, 2> lines_;    // for Detune
    std::array<PitchHead, 2> heads_;
    std::array<double, 2> low_{};
};

enum class StringTuning : int { Drone = 0, Fifths, Major, Minor, Chromatic, kCount };

/** Undamped strings beside the played ones: they ring when their note or an overtone is played. */
class SympatheticStrings {
public:
    static constexpr int kStrings = 13;
    void prepare(double sampleRate);
    void reset(bool on, int tuning, int key) noexcept;
    /** key 0 = C; decay in seconds (to -60 dB); tone, level 0..1. */
    void process(float* const* ch, int nch, int n, bool on, int tuning, int key, double decay, double tone, double level) noexcept;
private:
    void clear() noexcept;
    double sr_ = 48000.0, high_ = 0.0, input_ = 0.0, wet_ = 0.0, reference_ = 0.0;
    bool snap_ = true;
    SwitchFade fade_;                   // type = tuning and key together
    LinearSmoother logDecay_, tone_, level_;
    struct String { double hz = 0.0; pedals::DelayLine line; double low = 0.0, rest = 0.0; };
    std::array<String, kStrings> strings_;
};

enum class EnsembleType : int { Section = 0, Double, Musette, kCount };

/** A section around one player: each voice has its own timing, drift, vibrato, tone and seat. Musette adds the
    evenly detuned reeds of an accordion. */
class Ensemble {
public:
    static constexpr int kVoices = 8;
    struct Settings { double players = 6.0, detune = 0.4, width = 0.8, mix = 0.5; }; // players 2..8, others 0..1
    void prepare(double sampleRate);
    void reset(bool on, int type) noexcept;
    void process(float* const* ch, int nch, int n, bool on, int type, const Settings& s) noexcept;
private:
    void clear() noexcept;
    double sr_ = 48000.0;
    bool snap_ = true;
    SwitchFade fade_;
    LinearSmoother detune_, width_, mix_;
    double detuneNow_ = 0.0;
    std::array<double, kVoices> left_{}, right_{};
    PitchLine line_;
    std::array<PitchHead, 2> reeds_;
    struct Voice { double drift = 0.0, sway = 0.0, vibrato = 0.0, low = 0.0; LinearSmoother gain; };
    std::array<Voice, kVoices> voices_;
};

} // namespace nightrig::acousticfx
