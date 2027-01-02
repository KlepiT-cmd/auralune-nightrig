#pragma once
#include "HeadModel.h"
#include "nightrig/core/Biquad.h"
#include "nightrig/pedals/FrontPedals.h"
#include "nightrig/core/Oversampler.h"
#include "nightrig/core/RcNetwork.h"
#include "nightrig/core/Waveshaper.h"
#include <array>

namespace nightrig::amp {

/** Everything on the front panel, already smoothed. */
struct Panel {
    std::array<double, kNumKnobs> knobs{}; // 0..10
    double bright = 0.0;                   // 0 = off .. 1 = on; ramped, so the switch does not click
    double sag = 0.5, bias = 0.5;          // 0..1, 0.5 = as designed
};

/** The drive pedal in front of the head. It shares the head's oversampled section, so it adds no latency. */
struct DriveSettings { bool on = false; int type = 0; double drive = 5.0, tone = 5.0, level = 5.0; };

/** Runs one HeadModel: mono, in volts, at the oversampled rate. Real-time safe. */
class HeadEngine {
public:
    void prepare(double sampleRate, int maxBlock, int oversampling);
    void setOversampling(int factor) noexcept;         // clears state
    void select(int head, int mode) noexcept;          // clears state
    void reset() noexcept;
    int latencySamples() const noexcept { return os_.latencySamples(); }
    int head() const noexcept { return head_; }
    int mode() const noexcept { return mode_; }

    /** in/out: base-rate samples; 0 dBFS in = kInputVolts peak. n <= maxBlock. */
    void process(const double* in, double* out, int n, const Panel& panel, const DriveSettings& drive = {}) noexcept;
    void resetDrive(const DriveSettings& d) noexcept { drive_.reset(d.on, d.type); }

    static constexpr double kInputVolts = 1.5;
    /** Audio-taper pot law: 10 % at half rotation. */
    static double audioTaper(double x) noexcept;

private:
    struct OnePole {
        double a = 0.0, z = 0.0;
        void setFrequency(double hz, double fs) noexcept;
        double low(double x) noexcept { z += a * (x - z); return z; }
        double high(double x) noexcept { return x - low(x); }
    };
    struct Filter { // double-precision biquad with a skip flag
        BiquadCoeffs c; double s1 = 0.0, s2 = 0.0; bool active = false;
        double process(double x) noexcept {
            if (!active) return x;
            const double y = c.b0 * x + s1;
            s1 = c.b1 * x - c.a1 * y + s2; s2 = c.b2 * x - c.a2 * y;
            return y;
        }
        void set(FilterType t, double hz, double q, double db, double fs) noexcept;
        void reset() noexcept { s1 = s2 = 0.0; }
    };
    struct Stage {
        RcNetwork divider; bool hasDivider = false;
        Filter cathode;
        AntialiasedClipper clip;
        OnePole coupling;
        double gridCharge = 0.0;
        double idle = 0.0, idleOut = 0.0; // operating point: curvature towards cutoff
        void reset() noexcept;
    };

    const HeadModel& model() const noexcept { return headModels()[static_cast<size_t>(head_)]; }
    const ModeModel& modeModel() const noexcept { return model().modes[static_cast<size_t>(mode_)]; }
    void configure() noexcept;                          // fixed parts, after select or rate change
    void updatePanel(const Panel& p) noexcept;          // pots
    void buildDivider(RcNetwork& net, const Divider& d, double position, double bright) noexcept;
    void buildToneStack(const Panel& p) noexcept;
    void buildTweed(RcNetwork& net, double volume, double tone) noexcept;
    double tube(Stage& s, const Triode& t, double grid) noexcept;

    Oversampler os_;
    pedals::DrivePedal drive_;
    double baseRate_ = 48000.0, fs_ = 192000.0;
    int head_ = 0, mode_ = 0;
    Panel last_{};
    bool dirty_ = true;

    std::array<Stage, kMaxTriodes> stages_{};
    RcNetwork parallel_;                 // second volume of jumpered channels
    RcNetwork tone_;
    OnePole cut_, transformerLow_, transformerHigh_;
    Filter presence_, depth_, speakerBump_, speakerRise_;
    AntialiasedClipper driver_, pushA_, pushB_, notch_;
    double gridCharge_ = 0.0, supply_ = 0.0, masterGain_ = 1.0, masterNow_ = 1.0;
    bool snapMaster_ = true;
    double chargeRate_ = 0.0, releaseRate_ = 0.0, sagAttack_ = 0.0, sagRelease_ = 0.0;
};

} // namespace nightrig::amp
