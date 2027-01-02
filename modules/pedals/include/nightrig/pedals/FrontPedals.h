// Pedals in front of the amplifier: compressor, wah and drive. See docs/dsp/nightrig-pedals.md.
#pragma once
#include "nightrig/core/Biquad.h"
#include "nightrig/core/Smoother.h"
#include "nightrig/core/Waveshaper.h"
#include <array>

namespace nightrig::pedals {

/** One-knob sustain compressor: peak detector, soft knee, automatic make-up. Mono. */
class Compressor {
public:
    void prepare(double sampleRate) noexcept;
    void reset(bool on) noexcept;
    /** sustain and level: 0..10; level 5 = unity. key: detector input, e.g. the louder of two linked
        channels; nullptr = x itself. */
    void process(double* x, int n, bool on, double sustain, double level, const double* key = nullptr) noexcept;
private:
    LinearSmoother mix_, level_, sustain_;
    double attack_ = 0.0, release_ = 0.0, env_ = 0.0;
    bool snap_ = true;               // first block after a reset: no ramps
};

/** Swept resonant band-pass; follows the playing (auto) or the position control (manual). Mono. */
class Wah {
public:
    void prepare(double sampleRate) noexcept;
    void reset(bool on) noexcept;
    /** key: detector input for linked channels; nullptr = x itself. */
    void process(double* x, int n, bool on, bool manual, double position, double sensitivity, const double* key = nullptr) noexcept;
private:
    LinearSmoother mix_;
    double sr_ = 48000.0, attack_ = 0.0, release_ = 0.0, glide_ = 0.0;
    double env_ = 0.0, pos_ = 0.0, s1_ = 0.0, s2_ = 0.0;
};

constexpr int kNumDrives = 8;

/** One drive circuit as data: coupling, gain range, clipping elements, voicing. */
struct DriveModel {
    const char* name;            // generic, owner-approved name
    double inputLow;             // pickup loading by a low input impedance (Hz)
    double bass;                 // coupling high-pass in front of the clipper (Hz)
    double gainMinDb, gainMaxDb;
    double posKnee, negKnee;     // first clipper (V)
    double clean;                // unclipped signal added after the first clipper
    double rectify;              // 1 = full-wave octave
    double gain2Db;              // into the second clipper
    double posKnee2, negKnee2;   // 0 = no second clipper
    double bellHz, bellDb;       // fixed mid voicing
    double toneDark, toneBright; // range of the tone low-pass (Hz)
    double trimDb;               // Level 5 = as loud as the guitar at Drive 5 (the boost adds its gain on top)
    double hold = 0.0;           // share of a Drive change taken back by the output level, so loudness stays put
};
const std::array<DriveModel, kNumDrives>& driveModels() noexcept;

/** Boost, overdrive, distortion and fuzz. Mono, in volts, meant to run at an
    oversampled rate (inside the amplifier's oversampled section). */
class DrivePedal {
public:
    /** The table must outlive the pedal; the default is the guitar set. */
    explicit DrivePedal(const DriveModel* models = driveModels().data(), int count = kNumDrives) noexcept : models_(models), count_(count) {}
    void setSampleRate(double fs) noexcept;       // clears state
    void reset(bool on, int type) noexcept;
    /** drive, tone, level: 0..10. A type change fades through the dry signal. */
    void process(double* x, int n, bool on, int type, double drive, double tone, double level) noexcept;
private:
    struct OnePole {
        double a = 0.0, z = 0.0;
        void set(double hz, double fs) noexcept;
        double low(double x) noexcept { z += a * (x - z); return z; }
        double high(double x) noexcept { return x - low(x); }
    };
    void select(int type) noexcept;
    void clear() noexcept;
    const DriveModel* models_;
    int count_;
    double fs_ = 384000.0;
    int type_ = 0;
    bool snap_ = true;
    double gain_ = 1.0, level_ = 1.0, mix_ = 0.0, mixStep_ = 0.0;
    LinearSmoother amountKnob_, toneKnob_, levelKnob_;
    OnePole inputLow_, bass_, slew_, couple_, tone_, dc_;
    BiquadCoeffs bell_;
    double b1_ = 0.0, b2_ = 0.0;
    AntialiasedClipper clip1_, clip2_;
};

} // namespace nightrig::pedals
