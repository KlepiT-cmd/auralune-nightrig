// Sound-design effects for hybrid rock and electronic parts: a layer that plays along,
// a lo-fi converter and tempo-locked chopping. See docs/dsp/nightrig-keysfx.md.
#pragma once
#include "nightrig/core/Biquad.h"
#include "nightrig/core/Module.h"
#include "nightrig/core/Smoother.h"
#include "nightrig/pedals/SpacePedals.h"
#include <array>
#include <complex>

namespace nightrig::pedals {

enum class LayerType : int { Strings = 0, HighStrings, SawSynth, Chip, DarkOrgan, Bell, kCount };

/** Hears which notes are played (C2 to C7, several at once) and plays its own oscillators along.
    Expects blocks of up to 32 samples. */
class NoteLayer {
public:
    static constexpr int kLowest = 36, kNotes = 61, kVoices = 12, kPartials = 8;
    void prepare(double sampleRate);
    void reset(bool on, int type) noexcept;
    /** Listens to key (mono) and adds the layer to ch. Knobs 0..1; direct is the gain left to ch itself. */
    void process(const double* key, float* const* ch, int nch, int n, bool on, int type, double swell, double release, double tone, double level, double direct = 1.0) noexcept;
    /** How strongly a MIDI note is sounding, 0 = silent (tests). */
    double noteLevel(int midi) const noexcept { return voices_[static_cast<size_t>(midi - kLowest)].env; }
    bool ringing() const noexcept { return ringing_; }
    /** Time for a released note to fall by 60 dB. release 0..1. */
    static double releaseSeconds(double release) noexcept;
    /** Longest time a note is still held after the instrument has stopped, until its resonator has died away. */
    static constexpr double kHoldSeconds = 0.7;
private:
    struct Voice {
        std::complex<double> pole, z1, z2;     // two equal resonators on the note
        double feed = 0.0, magnitude = 0.0, peak = 0.0, target = 0.0, env = 0.0;
        double phase[2] = {}, step[2] = {}, drift = 0.0;
        double partial[2][kPartials] = {};     // phases of the additive sounds
        int seen = 0;                          // control periods in a row in which the note stood out
        int hidden = 0;                        // ... in which lower notes explained it
        bool held = false;
    };
    void clear() noexcept;
    void listen() noexcept;
    void control() noexcept;
    void play(float* const* ch, int nch, int from, int to, double up, double down) noexcept;
    double lowpass(double hz) const noexcept;
    double sr_ = 48000.0, slowRate_ = 24000.0, sum_ = 0.0, wobble_ = 0.0, cut_ = 1.0;
    int decimate_ = 2, count_ = 0, sinceListen_ = 0, listenEvery_ = 32, type_ = 0;
    bool snap_ = true, first_ = true, ringing_ = false;
    std::array<Voice, kNotes> voices_;
    LinearSmoother active_, level_, cutoff_, direct_;
    std::array<double, 2> low1_{}, low2_{};
};

/** Coarser bits and sample rate. The folding is the effect, so nothing is filtered away. */
class LoFi {
public:
    void prepare(double sampleRate);
    void reset(bool on) noexcept;
    /** bits 2..16, rate in Hz, mix 0..1. */
    void process(float* const* ch, int nch, int n, bool on, double bits, double rate, double mix) noexcept;
private:
    double sr_ = 48000.0, phase_ = 1.0;
    bool snap_ = true;
    LinearSmoother mix_, bits_;
    std::array<double, 2> held_{};
};

enum class ChopType : int { Pulse = 0, Reverse, Stutter, Scratch, kCount };

/** Position in the song. bpm <= 0: the host gives no tempo. */
struct Beat { double bpm = 0.0, position = 0.0; bool playing = false; };

/** The song position offset samples into the block. Hosts can send NaN, infinite or absurd values: a bad
    tempo counts as unknown, a bad position as a stopped transport. */
Beat beatAt(const ProcessContext& ctx, int offset, double sampleRate) noexcept;

/** Cuts the sound into slices on the beat: pulses it, plays it backwards, repeats it or
    moves it to and fro like a record under the hand. */
class Chopper {
public:
    static constexpr double kFallbackBpm = 120.0, kMinBpm = 40.0, kMaxBpm = 400.0, kMaxBeats = 2.0;
    void prepare(double sampleRate);
    void reset(bool on, int type) noexcept;
    /** beats: slice length; shape and mix 0..1. beat.position belongs to the first sample. */
    void process(float* const* ch, int nch, int n, bool on, int type, double beats, double shape, double mix, const Beat& beat) noexcept;
private:
    struct Slice { double number = 0.0, phase = 0.0; int age = 0, length = 16, repeats = 2; bool valid = false; }; // age and length in samples
    struct Read { double gain, delay; };
    void startSlice(double step, bool fadeOver) noexcept;
    Read readOf(const Slice& slice, double shape) const noexcept;
    double sr_ = 48000.0, position_ = 0.0, beats_ = 0.5, blend_ = 1.0;
    int type_ = 0;
    Slice now_, before_;                     // before_ is heard while blend_ < 1
    bool snap_ = true;
    LinearSmoother active_, mix_, shape_;
    std::array<DelayLine, 2> lines_;
};

} // namespace nightrig::pedals
