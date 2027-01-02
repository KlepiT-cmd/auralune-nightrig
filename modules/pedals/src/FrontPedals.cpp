#include "nightrig/pedals/FrontPedals.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::pedals {

static double rate(double seconds, double fs) noexcept { return 1.0 - std::exp(-1.0 / (seconds * fs)); }

/** Crossfade position without corners. */
static double smooth(double t) noexcept { return t * t * (3.0 - 2.0 * t); }

// --- Compressor -------------------------------------------------------------
void Compressor::prepare(double sampleRate) noexcept {
    mix_.prepare(sampleRate, 0.020);
    level_.prepare(sampleRate, 0.030);
    sustain_.prepare(sampleRate, 0.030);
    attack_ = rate(0.004, sampleRate);
    release_ = rate(0.180, sampleRate);
}

void Compressor::reset(bool on) noexcept {
    mix_.setImmediate(on ? 1.0f : 0.0f);
    env_ = 0.0;
    snap_ = true;
}

void Compressor::process(double* x, int n, bool on, double sustain, double level, const double* key) noexcept {
    mix_.setTarget(on ? 1.0f : 0.0f);
    level_.setTarget(static_cast<float>(dbToGain((level - 5.0) * 3.0)));
    sustain_.setTarget(static_cast<float>(sustain));
    if (snap_) { level_.setImmediate(level_.target()); sustain_.setImmediate(sustain_.target()); snap_ = false; }
    if (!on && !mix_.isSmoothing()) { // keep listening, so switching on starts at the right gain
        for (int i = 0; i < n; ++i) { const double a = std::fabs(key != nullptr ? key[i] : x[i]); env_ += (a > env_ ? attack_ : release_) * (a - env_); }
        return;
    }
    constexpr double kSlope = 1.0 - 1.0 / 5.0, kKnee = 10.0; // 5:1
    for (int i = 0; i < n; ++i) {
        const double a = std::fabs(key != nullptr ? key[i] : x[i]);
        env_ += (a > env_ ? attack_ : release_) * (a - env_);
        const double threshold = -22.0 - 2.8 * sustain_.next();
        const double over = 20.0 * std::log10(env_ + 1e-7) - threshold;
        const double reduce = over <= -kKnee * 0.5 ? 0.0
                            : over >= kKnee * 0.5 ? over
                                                  : (over + kKnee * 0.5) * (over + kKnee * 0.5) / (2.0 * kKnee);
        const double makeup = -17.5 - threshold; // keeps ordinary playing equally loud at any setting
        const double y = x[i] * dbToGain(kSlope * (makeup - reduce)) * level_.next();
        x[i] += smooth(mix_.next()) * (y - x[i]);
    }
}

// --- Wah --------------------------------------------------------------------
void Wah::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    mix_.prepare(sampleRate, 0.020);
    attack_ = rate(0.010, sampleRate);
    release_ = rate(0.160, sampleRate);
    glide_ = rate(0.012, sampleRate);
}

void Wah::reset(bool on) noexcept {
    mix_.setImmediate(on ? 1.0f : 0.0f);
    env_ = pos_ = s1_ = s2_ = 0.0;
}

void Wah::process(double* x, int n, bool on, bool manual, double position, double sensitivity, const double* key) noexcept {
    mix_.setTarget(on ? 1.0f : 0.0f);
    if (!on && !mix_.isSmoothing()) { env_ = s1_ = s2_ = 0.0; return; }
    const double k = 1.0 / 4.5; // 1/Q
    const double sense = 0.8 * std::pow(10.0, sensitivity * 0.13);
    for (int i = 0; i < n; ++i) {
        const double a = std::fabs(key != nullptr ? key[i] : x[i]);
        env_ += (a > env_ ? attack_ : release_) * (a - env_);
        const double target = manual ? position * 0.1 : std::min(1.0, position * 0.06 + sense * env_);
        pos_ += glide_ * (target - pos_);
        const double g = std::tan(kPi * std::min(0.45 * sr_, 350.0 * std::pow(6.6, pos_)) / sr_);
        const double v1 = (s1_ + g * (x[i] - s2_)) / (1.0 + g * (g + k)), v2 = s2_ + g * v1;
        s1_ = 2.0 * v1 - s1_;
        s2_ = 2.0 * v2 - s2_;
        const double y = 2.6 * k * v1 + 0.25 * v2; // resonance plus some body below it
        x[i] += smooth(mix_.next()) * (y - x[i]);
    }
}

// --- Drive ------------------------------------------------------------------
const std::array<DriveModel, kNumDrives>& driveModels() noexcept {
    // Silicon diodes conduct near 0.6 V, germanium near 0.3 V, a 9 V op-amp stage clips near 4 V.
    static const std::array<DriveModel, kNumDrives> models = { {
        //                      inLow  bass gmin gmax  k+    k-   clean rect g2   k2+   k2-   bell   dB  dark    bright  trim
        { "Clean Boost",        20e3,  15,  0,   20, 4.0,  4.0,  0.0, 0.0, 0,  0.0,  0.0,  1000,  0, 1500, 18000, 0 },
        { "Green Drive",        20e3, 720, 21,   41, 0.60, 0.60, 1.0, 0.0, 0,  0.0,  0.0,  1000,  0,  700,  6500, -12.0 },
        { "Transparent Drive",  20e3, 110,  6,   34, 0.90, 0.65, 1.0, 0.0, 0,  0.0,  0.0,  1000,  0, 1500, 14000, -14.6 },
        { "Bluesbreak",         20e3, 160, 12,   40, 0.75, 0.75, 0.4, 0.0, 0,  0.0,  0.0,   900,  2, 1000,  9000, -14.7 },
        { "Distortion",         20e3,  70, 14,   56, 4.00, 4.00, 0.0, 0.0, 0,  0.60, 0.60,  900, -4, 1000,  9000, -12.2 },
        { "Silicon Fuzz",        7e3,  70, 20,   58, 0.30, 0.90, 0.0, 0.0, 14, 0.50, 0.40,  700, -3, 1200,  9000, -10.5 },
        { "Germanium Fuzz",    3.5e3,  50, 12,   46, 0.22, 0.70, 0.0, 0.0,  6, 0.45, 0.30,  600,  2,  900,  6000, -10.1 },
        { "Octave Fuzz",         8e3, 150, 20,   50, 0.50, 0.50, 0.0, 1.0,  8, 0.45, 0.45, 1000,  0, 1500, 10000, -10.9 },
    } };
    return models;
}

void DrivePedal::OnePole::set(double hz, double fs) noexcept { a = 1.0 - std::exp(-kTwoPi * std::min(hz, 0.45 * fs) / fs); }

void DrivePedal::setSampleRate(double fs) noexcept {
    fs_ = fs;
    mixStep_ = 1.0 / (0.020 * fs);
    for (auto* s : { &amountKnob_, &toneKnob_, &levelKnob_ }) s->prepare(fs, 0.030);
    select(type_);
}

void DrivePedal::clear() noexcept {
    for (auto* p : { &inputLow_, &bass_, &slew_, &couple_, &tone_, &dc_ }) p->z = 0.0;
    b1_ = b2_ = 0.0;
    clip1_.reset(); clip2_.reset();
    snap_ = true;
}

void DrivePedal::select(int type) noexcept {
    type_ = std::clamp(type, 0, count_ - 1);
    const auto& m = models_[type_];
    inputLow_.set(m.inputLow, fs_);
    bass_.set(m.bass, fs_);
    couple_.set(30.0, fs_);
    dc_.set(12.0, fs_);
    bell_ = designBiquad(FilterType::Bell, m.bellHz, 0.7, m.bellDb, fs_);
    clear();
}

void DrivePedal::reset(bool on, int type) noexcept { select(type); mix_ = on ? 1.0 : 0.0; }

void DrivePedal::process(double* x, int n, bool on, int type, double drive, double tone, double level) noexcept {
    if (mix_ <= 0.0) {
        if (!on) return;
        select(type);
    }
    const auto& m = models_[type_];
    const double target = on && type == type_ ? 1.0 : 0.0;
    amountKnob_.setTarget(static_cast<float>(drive));
    toneKnob_.setTarget(static_cast<float>(tone));
    levelKnob_.setTarget(static_cast<float>(level));
    if (snap_) for (auto* s : { &amountKnob_, &toneKnob_, &levelKnob_ }) s->setImmediate(s->target());
    const double amount = amountKnob_.skip(n) * 0.1, range = m.gainMaxDb - m.gainMinDb;
    const double wantGain = dbToGain(m.gainMinDb + range * amount);
    const double wantLevel = dbToGain(m.trimDb - m.hold * range * (amount - 0.5)) * (std::pow(81.0, levelKnob_.skip(n) * 0.1) - 1.0) / 8.0; // audio taper, 5 = 1
    const double slewFrom = slew_.a, toneFrom = tone_.a;
    slew_.set(std::clamp(1.2e6 / wantGain, 2500.0, 20000.0), fs_); // gain-bandwidth of the stage
    tone_.set(m.toneDark * std::pow(m.toneBright / m.toneDark, toneKnob_.skip(n) * 0.1), fs_);
    const double slewStep = snap_ ? 0.0 : (slew_.a - slewFrom) / n, toneStep = snap_ ? 0.0 : (tone_.a - toneFrom) / n;
    const double slewTo = slew_.a, toneTo = tone_.a;
    if (snap_) { gain_ = wantGain; level_ = wantLevel; snap_ = false; }
    else { slew_.a = slewFrom; tone_.a = toneFrom; }
    const double gainStep = (wantGain - gain_) / n, levelStep = (wantLevel - level_) / n;
    const double g2 = dbToGain(m.gain2Db);
    for (int i = 0; i < n; ++i) {
        gain_ += gainStep;
        level_ += levelStep;
        slew_.a += slewStep;
        tone_.a += toneStep;
        const double in = inputLow_.low(x[i]);
        double v = slew_.low(bass_.high(in) * gain_);
        if (m.rectify > 0.0) v = 1.6 * couple_.high(std::sqrt(v * v + 0.01) - 0.1);
        v = clip1_.process(v, m.posKnee, m.negKnee) + m.clean * in;
        if (m.posKnee2 > 0.0) v = clip2_.process((m.rectify > 0.0 ? v : couple_.high(v)) * g2, m.posKnee2, m.negKnee2);
        const double b = bell_.b0 * v + b1_;
        b1_ = bell_.b1 * v - bell_.a1 * b + b2_;
        b2_ = bell_.b2 * v - bell_.a2 * b;
        const double y = dc_.high(tone_.low(b)) * level_;
        mix_ = target > mix_ ? std::min(target, mix_ + mixStep_) : std::max(target, mix_ - mixStep_);
        x[i] += smooth(mix_) * (y - x[i]);
    }
    slew_.a = slewTo;
    tone_.a = toneTo;
}

} // namespace nightrig::pedals
