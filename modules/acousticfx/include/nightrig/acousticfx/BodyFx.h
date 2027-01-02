// Resonating bodies and mutes. See docs/dsp/nightrig-acousticfx.md.
#pragma once
#include "AcousticVoice.h"

namespace nightrig::acousticfx {

/** Fades an effect in and out and hides a change of type: out, change, wait until its memory has filled, in. */
class SwitchFade {
public:
    void prepare(double sampleRate, double warmUpSeconds) noexcept { fade_.prepare(sampleRate, 0.030); warmLength_ = static_cast<int>(warmUpSeconds * sampleRate); }
    void reset(bool on, int type) noexcept { fade_.setImmediate(on ? 1.0f : 0.0f); type_ = type; warm_ = 0; }
    /** Once per block. False: the effect is silent and need not run. fresh: clear the memory and use type(). */
    bool update(bool on, int type, int n, bool& fresh) noexcept;
    int type() const noexcept { return type_; }
    double next() noexcept { const double t = fade_.next(); return t * t * (3.0 - 2.0 * t); }
private:
    LinearSmoother fade_;
    int type_ = 0, warm_ = 0, warmLength_ = 0;
};

constexpr int kNumBodies = 10, kNumMutes = 7;
const char* bodyName(int type) noexcept;
const char* muteName(int type) noexcept;

/** The box, bell or bore around the string or reed as a bank of resonances. Gives a dry pickup its wood back. */
class BodyResonator {
public:
    static constexpr int kModes = 24;
    void prepare(double sampleRate) noexcept;
    void reset(bool on, int type) noexcept;
    /** size: 0..10, 5 = natural, smaller = higher; ring 0..10; mix 0..1. */
    void process(double* const* ch, int nch, int n, bool on, int type, double size, double ring, double mix) noexcept;
private:
    struct Mode { double hz = 100.0, q = 10.0, gain = 0.0; };
    void select(int type) noexcept;
    double sr_ = 48000.0;
    bool snap_ = true;
    SwitchFade fade_;
    LinearSmoother size_, ring_, mix_;
    std::array<Mode, kModes> modes_{};
    std::array<std::array<Svf, kModes>, 2> state_{};
};

/** Mutes for brass and strings. Closing one moves its filters, so a moving hand is heard as "wah". */
class Mute {
public:
    void prepare(double sampleRate) noexcept;
    void reset(bool on, int type) noexcept;
    /** close, motion 0..1: motion lets loud notes open the mute. level 0..10, 5 = unity. */
    void process(double* const* ch, int nch, int n, bool on, int type, double close, double motion, double level) noexcept;
    double closed() const noexcept { return closed_; }
private:
    struct Coeffs { double high = 0.0, low = 0.0, lowK = 1.4, bell1 = 0.0, bell2 = 0.0, gain1 = 0.0, gain2 = 0.0, trim = 1.0; };
    Coeffs design(int type, double closed) const noexcept;
    double sr_ = 48000.0, env_ = 0.0, up_ = 0.0, down_ = 0.0, closed_ = 0.0;
    bool snap_ = true;
    SwitchFade fade_;
    LinearSmoother close_, motion_, level_;
    Coeffs now_;
    std::array<std::array<Svf, 4>, 2> state_{};
};

} // namespace nightrig::acousticfx
