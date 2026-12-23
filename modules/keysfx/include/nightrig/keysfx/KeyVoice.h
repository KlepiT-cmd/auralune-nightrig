// What a pianist or organist hears in the instrument itself: body, attack, tone and
// sympathetic strings, voiced per keyboard. See docs/dsp/nightrig-keysfx.md.
#pragma once
#include "nightrig/core/Biquad.h"
#include "nightrig/core/Smoother.h"
#include "nightrig/pedals/FrontPedals.h"
#include "nightrig/pedals/SpacePedals.h"
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace nightrig::keysfx {

constexpr int kNumKeyboards = 8, kNumVoiceKnobs = 5;
constexpr int kNumKeyDrives = 4;

/** One kind of keyboard as data. Knobs at 5 (resonance at 0) leave the sound untouched. */
struct KeyboardModel {
    const char* name;            // generic
    const char* blurb;           // one line for the UI
    std::array<const char*, kNumVoiceKnobs> labels; // body, attack, tone, resonance, width; nullptr = not on this keyboard
    double bodyHz, bodyDb;       // band: centre and range (+-dB)
    double attackHz, attackDb;   // onsets above this frequency, range (+-dB)
    double toneHz, toneDb;       // gentle high shelf: corner and range (+-dB)
    double stringHz;             // lowest of twelve sympathetic strings, a semitone apart
    double stringSeconds, stringDamp, stringGain; // RT60, loss of highs (Hz), level at full
    std::vector<std::pair<const char*, float>> starter; // settings that differ from "everything off"
};
const std::array<KeyboardModel, kNumKeyboards>& keyboards() noexcept;
/** Preamplifiers for keyboards; run by pedals::DrivePedal. */
const std::array<pedals::DriveModel, kNumKeyDrives>& keyDriveModels() noexcept;

/** Twelve strings with free dampers, excited by the playing. Mono in, stereo out. */
class SympatheticStrings {
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    /** Adds the strings to ch. amount 0..1. A keyboard change fades out, retunes and fades in. */
    void process(double* const* ch, int nch, int n, int keyboard, double amount) noexcept;
    bool active() const noexcept { return active_; }
private:
    static constexpr size_t kStrings = 12;
    void tune(int keyboard) noexcept;
    double sr_ = 48000.0, inputHigh_ = 0.0, inputA_ = 0.0, dampA_ = 0.0;
    int keyboard_ = 0;
    bool snap_ = true, active_ = false;
    LinearSmoother wet_, send_;
    std::array<pedals::DelayLine, kStrings> lines_;
    std::array<double, kStrings> delay_{}, loss_{}, damp_{};
};

class KeyVoice {
public:
    struct Knobs { double body = 5.0, attack = 5.0, tone = 5.0, strings = 0.0, width = 5.0; }; // 0..10
    void prepare(double sampleRate);
    void reset() noexcept;
    void process(double* const* ch, int nch, int n, int keyboard, const Knobs& k) noexcept;
    bool stringsActive() const noexcept { return strings_.active(); }
private:
    void select(int keyboard) noexcept;
    double sr_ = 48000.0;
    bool snap_ = true;               // first block after a reset: no ramps
    int keyboard_ = 0;               // whose filters are running; a change passes through the flat setting
    LinearSmoother body_, tone_, attack_, width_; // gain - 1 of each band (attack: dB)
    std::array<Biquad, 2> band_;
    std::array<double, 2> shelf_{}, split_{};
    double shelfA_ = 0.0, splitA_ = 0.0;
    double fast_ = 0.0, slow_ = 0.0, lift_ = 0.0;
    double fastUp_ = 0.0, fastDown_ = 0.0, slowUp_ = 0.0, slowDown_ = 0.0, liftRate_ = 0.0;
    SympatheticStrings strings_;
};

} // namespace nightrig::keysfx
