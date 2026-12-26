// Effects made for voices: harmonies, talking synthesiser, doubling, small speakers and ducked echoes.
// All expect blocks of up to kBlock samples. See docs/dsp/nightrig-vocalfx.md.
#pragma once
#include "nightrig/core/Biquad.h"
#include "nightrig/core/Smoother.h"
#include "nightrig/core/Waveshaper.h"
#include "nightrig/pedals/HybridFx.h"
#include "nightrig/pedals/SpacePedals.h"
#include "nightrig/vocalfx/PitchEngine.h"
#include <array>

namespace nightrig::vocalfx {

constexpr int kBlock = 32;

enum class HarmonyType : int { ThirdAbove = 0, ThirdBelow, FifthAbove, OctaveAbove, OctaveBelow, ThirdAndFifth, ThirdsAround, Choir, kCount };

/** Up to three more singers on the notes of the scale. */
class Harmonies {
public:
    static constexpr int kSingers = 3;
    struct Settings { int type = 0; double spread = 0.7, formant = 1.0, level = 0.0; bool correct = false; int key = 0; Scale scale = Scale::Chromatic; };
    void prepare(double sampleRate) noexcept;
    void reset(bool on) noexcept;
    /** Writes the harmonies alone to out; false = silent, out untouched. */
    bool process(const VoiceMemory& memory, const PitchTracker& tracker, double* const* out, int nch, int n, bool on, const Settings& s) noexcept;
private:
    double sr_ = 48000.0;
    bool snap_ = true;
    int ringing_ = 0; // samples
    std::array<PitchHead, kSingers> heads_;
    std::array<LinearSmoother, kSingers> gain_;
    LinearSmoother active_, level_, spread_;
};

enum class RobotType : int { TalkingSynth = 0, Robot, ChordMachine, Whisper, TalkBox, kCount };

/** Channel vocoder with its own carrier, which follows the notes that are sung. */
class TalkingSynth {
public:
    static constexpr int kBands = 20, kOscillators = 4;
    struct Settings { int type = 0; double pitch = 0.0, tone = 0.5, smear = 0.3, mix = 1.0; int key = 0; Scale scale = Scale::Chromatic; }; // pitch in semitones, others 0..1
    void prepare(double sampleRate) noexcept;
    void reset(bool on) noexcept;
    void process(float* const* ch, int nch, int n, bool on, const PitchTracker::Reading& sung, const Settings& s) noexcept;
private:
    using Bands = std::array<double, kBands>;
    void clear() noexcept;
    double sr_ = 48000.0;
    bool snap_ = true, running_ = false;
    uint32_t seed_ = 1;
    std::array<double, kOscillators> phase_{}, note_{};
    std::array<LinearSmoother, kOscillators> oscGain_;
    LinearSmoother active_, mix_, tone_, noise_, pulse_;
    Bands g_{}, norm_{};                      // band-pass coefficients
    std::array<std::array<Bands, 4>, 2> z_{}; // [voice, carrier][two sections of two states]
    Bands voiceLevel_{}, carrierLevel_{}, weight_{};
};

/** Delayed copies that wander like a second take. */
class Doubler {
public:
    void prepare(double sampleRate);
    void reset(bool on, int type) noexcept;
    /** type: Tight, Wide, Four Voices, Slap. loose, width and level 0..1. */
    void process(float* const* ch, int nch, int n, bool on, int type, double loose, double width, double level) noexcept;
private:
    double sr_ = 48000.0, time_ = 0.0;
    int type_ = 0, warmUp_ = 0;
    bool snap_ = true;
    LinearSmoother active_, loose_, width_, level_;
    std::array<pedals::DelayLine, 2> lines_;
    std::array<double, 2> low_{};
    double lowA_ = 0.0;
};

/** Telephone, radio, megaphone: a narrow band, a resonance and some dirt, optionally with a coarse converter. */
class SmallSpeaker {
public:
    void prepare(double sampleRate);
    void reset(bool on, int type) noexcept;
    /** size 0..1 (0.5 = as modelled), dirt, crush and mix 0..1. */
    void process(float* const* ch, int nch, int n, bool on, int type, double size, double dirt, double crush, double mix) noexcept;
private:
    void tune(double scale) noexcept;
    double sr_ = 48000.0;
    int type_ = 0;
    bool snap_ = true;
    LinearSmoother active_, mix_, size_, dirt_;
    std::array<std::array<Biquad, 5>, 2> filters_; // low cut, resonance, high cut twice, low cut behind the dirt
    std::array<AntialiasedClipper, 2> clip_;
    pedals::LoFi crush_;
};

/** Turns echoes and reverb down while the voice sounds and lets them bloom in the gaps. */
class Ducker {
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;
    /** presence: 0 = pause, 1 = singing, relative to the recent loudest singing. */
    void listen(const double* key, float* presence, int n) noexcept;
private:
    double level_ = 0.0, loud_ = 0.0, presence_ = 0.0, up_ = 0.0, down_ = 0.0, forget_ = 0.0, attack_ = 0.0, release_ = 0.0;
};

} // namespace nightrig::vocalfx
