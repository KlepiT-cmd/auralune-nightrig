// What shapes the instrument itself: a voice tuned per instrument, a tamer for squeaks, bow and
// breath noise, and a swell that hides the start of each note. See docs/dsp/nightrig-acousticfx.md.
#pragma once
#include "nightrig/core/Smoother.h"
#include "nightrig/pedals/FrontPedals.h"
#include <array>
#include <vector>

namespace nightrig::acousticfx {

constexpr int kNumInstruments = 16, kNumVoiceKnobs = 6;
constexpr int kNumAcousticDrives = 4;

enum class Family : int { Plucked = 0, Bowed, Brass, Woodwind, Folk, kCount };

struct Setting { const char* id; float value; };

/** One instrument as data. */
struct InstrumentModel {
    const char* name;                    // generic
    const char* blurb;                   // one line for the UI
    Family family;
    double warmHz, presenceHz, airHz;    // where the voice knobs work on this instrument
    double tameHz;                       // squeaks, bow and breath noise live above this
    std::vector<Setting> starter; // settings that differ from "everything off"
};
const std::array<InstrumentModel, kNumInstruments>& instruments() noexcept;
/** Microphones and small amplifiers; run by pedals::DrivePedal. */
const std::array<pedals::DriveModel, kNumAcousticDrives>& acousticDriveModels() noexcept;

/** State-variable filter (trapezoidal): stays stable while it is swept. k = 1/Q. */
struct Svf {
    double z1 = 0.0, z2 = 0.0, band = 0.0, low = 0.0;
    void tick(double x, double g, double k) noexcept {
        band = (z1 + g * (x - z2)) / (1.0 + g * (g + k));
        low = z2 + g * band;
        z1 = 2.0 * band - z1; z2 = 2.0 * low - z2;
    }
};

/** Warmth, presence, air, attack, taming and width. At 5 (Tame at 0) the sound stays untouched. */
class AcousticVoice {
public:
    struct Knobs { double warmth = 5.0, presence = 5.0, air = 5.0, attack = 5.0, tame = 0.0, width = 5.0; };
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;
    void process(double* const* ch, int nch, int n, int instrument, const Knobs& k) noexcept;
    double tamedDb() const noexcept { return tamed_; }
private:
    double sr_ = 48000.0;
    bool snap_ = true;                                          // first block after a reset: no ramps
    LinearSmoother warmth_, presence_, air_, attack_, tame_, width_;
    std::array<LogSmoother, 4> hz_;                             // warmth, presence, air, tame
    std::array<double, 4> coeff_{};
    std::array<Svf, 2> warm_, bright_;
    std::array<double, 2> shelf_{}, split_{};
    double fast_ = 0.0, slow_ = 0.0, lift_ = 0.0, high_ = 0.0, body_ = 0.0, tamed_ = 0.0;
    double fastUp_ = 0.0, fastDown_ = 0.0, slowUp_ = 0.0, slowDown_ = 0.0, liftRate_ = 0.0;
    double highUp_ = 0.0, highDown_ = 0.0, bodyUp_ = 0.0, bodyDown_ = 0.0, tameRate_ = 0.0;
};

/** Fades every new note in, so a plucked note sounds bowed. */
class Swell {
public:
    void prepare(double sampleRate) noexcept;
    void reset(bool on) noexcept;
    /** mix 0..1; both sides share one gain. */
    void process(double* const* ch, int nch, int n, bool on, double timeMs, double mix) noexcept;
private:
    double sr_ = 48000.0, fast_ = 0.0, slow_ = 0.0, whole_ = 0.0, position_ = 0.0; // fast, slow: overtones; whole: all of it
    double fastUp_ = 0.0, fastDown_ = 0.0, slowUp_ = 0.0, slowDown_ = 0.0;
    double overtones_ = 0.0;
    std::array<std::array<double, 2>, 2> last_{};
    int rest_ = 0;
    bool closing_ = false, armed_ = true, snap_ = true;
    LinearSmoother active_, mix_;
};

} // namespace nightrig::acousticfx
