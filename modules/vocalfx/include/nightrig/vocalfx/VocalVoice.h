// What shapes the voice itself: clean-up, tone per kind of voice and a two-speed leveller.
// See docs/dsp/nightrig-vocalfx.md.
#pragma once
#include "nightrig/core/Smoother.h"
#include "nightrig/pedals/FrontPedals.h"
#include <array>
#include <utility>
#include <vector>

namespace nightrig::vocalfx {

constexpr int kNumVoices = 8, kNumVoiceKnobs = 5, kNumVocalDrives = 4;

/** One kind of vocal track as data. */
struct VoiceModel {
    const char* name;            // generic
    const char* blurb;           // one line for the UI
    double chestHz, noseHz, presenceHz, airHz; // centres of the tone knobs
    std::vector<std::pair<const char*, float>> starter; // settings that differ from "everything off"
};
const std::array<VoiceModel, kNumVoices>& voices() noexcept;
/** Saturation stages for voices; run by pedals::DrivePedal. */
const std::array<pedals::DriveModel, kNumVocalDrives>& vocalDriveModels() noexcept;

/** Low cut, de-esser, pop filter, breath control and gate behind one switch. Both sides share all gains. */
class CleanUp {
public:
    struct Settings { double lowCutHz = 80.0, deEss = 0.0, dePop = 0.0, breath = 0.0, gateDb = -80.0; }; // amounts 0..1; gate -80 = off
    void prepare(double sampleRate) noexcept;
    void reset(bool on) noexcept;
    /** voiced: the pitch tracker hears a note. */
    void process(double* const* ch, int nch, int n, bool on, bool voiced, const Settings& s) noexcept;
    double essDb() const noexcept { return essDb_; } // current reduction, for the UI
private:
    struct Side { double c1 = 0.0, c2 = 0.0, h1 = 0.0, h2 = 0.0, p1 = 0.0, p2 = 0.0, q1 = 0.0, q2 = 0.0; };
    double sr_ = 48000.0, cut_ = 0.0, essDb_ = 0.0;
    double sibilance_ = 0.0, body_ = 0.0, ess_ = 0.0, thump_ = 0.0, rest_ = 0.0, pop_ = 0.0;
    double level_ = 0.0, loud_ = 0.0, breathDb_ = 0.0, gateDb_ = 0.0;
    int unvoiced_ = 0, hold_ = 0;
    bool snap_ = true, open_ = true;
    LinearSmoother mix_, essAmount_, popAmount_;
    LogSmoother cutHz_;
    std::array<Side, 2> side_{};
};

/** Chest, nose, presence, air and width. Knobs at 5 leave the sound untouched. */
class VoiceTone {
public:
    using Knobs = std::array<double, kNumVoiceKnobs>; // 0..10
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;
    void process(double* const* ch, int nch, int n, int voice, const Knobs& k) noexcept;
private:
    double sr_ = 48000.0;
    bool snap_ = true;               // first block after a reset: no ramps
    std::array<LinearSmoother, kNumVoiceKnobs> amount_;
    std::array<LogSmoother, 4> hz_;
    std::array<double, 4> g_{};
    std::array<std::array<std::array<double, 2>, 3>, 2> band_{};
    std::array<double, 2> shelf_{};
};

/** A slow stage rides the level of the phrase, a quick one catches the peaks. Automatic make-up, parallel mix. */
class Leveller {
public:
    struct Settings { double squash = 4.0, speed = 5.0, mix = 1.0, level = 5.0; }; // mix 0..1, others as on the panel
    void prepare(double sampleRate) noexcept;
    void reset(bool on) noexcept;
    /** gain receives what was applied, one per sample, so that harmonies can follow. */
    void process(double* const* ch, int nch, int n, bool on, const Settings& s, double* gain) noexcept;
    double reductionDb() const noexcept { return slow_ + fast_; }
private:
    double sr_ = 48000.0, power_ = 0.0, peak_ = 0.0, slow_ = 0.0, fast_ = 0.0, keyA_ = 0.0;
    std::array<double, 2> keyLow_{};
    bool snap_ = true;
    LinearSmoother active_, squash_, mix_, level_;
};

} // namespace nightrig::vocalfx
