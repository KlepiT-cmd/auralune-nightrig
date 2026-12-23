// Rotating horn and drum loudspeaker. See docs/dsp/nightrig-keysfx.md.
#pragma once
#include "nightrig/core/Biquad.h"
#include "nightrig/core/Smoother.h"
#include "nightrig/pedals/SpacePedals.h"
#include <array>

namespace nightrig::pedals {

enum class RotarySpeed : int { Brake = 0, Slow, Fast, kCount };

/** The input is summed to mono, split at 800 Hz and radiated by a horn and a drum
    that turn in opposite directions. Two microphones hear the moving sources:
    pitch, level and tone all follow from the geometry. Expects short blocks. */
class RotarySpeaker {
public:
    struct Settings {
        RotarySpeed speed = RotarySpeed::Slow;
        double balance = 0.5;   // 0 = drum only, 1 = horn only
        double accel = 0.5;     // 0 = sluggish, 1 = quick speed changes
        double distance = 0.4;  // 0 = close microphones, 1 = far
        double spread = 0.7;    // 0 = both microphones together, 1 = on opposite sides
    };
    void prepare(double sampleRate);
    void reset(bool on, RotarySpeed speed) noexcept;
    void process(float* const* ch, int nch, int n, bool on, const Settings& s) noexcept;
    double hornAngle() const noexcept { return horn_.phase; }   // 0..1 turns
    double drumAngle() const noexcept { return drum_.phase; }
    double hornSpeed() const noexcept { return horn_.hz; }      // turns per second

private:
    struct Rotor {
        double phase = 0.0, hz = 0.0;
        DelayLine line;
        std::array<double, 2> shade{};   // tone of the turned-away side, per microphone
    };
    void clear() noexcept;
    double sr_ = 48000.0;
    bool snap_ = true;                   // first block after a reset: no ramps
    int warmUp_ = 0;                     // samples before a freshly started rotor fades in
    LinearSmoother active_, hornGain_, drumGain_, distance_, spread_;
    std::array<Biquad, 2> low_, high_;   // fourth-order crossover
    Biquad hornPeak_, hornTop_;          // the horn's own voice
    Rotor horn_, drum_;
};

} // namespace nightrig::pedals
