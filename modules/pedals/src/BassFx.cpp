#include "nightrig/pedals/BassFx.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace nightrig::pedals {

static double rate(double seconds, double fs) noexcept { return 1.0 - std::exp(-1.0 / (seconds * fs)); }
static double smooth(double t) noexcept { return t * t * (3.0 - 2.0 * t); }

struct SvfOut { double low, band; };
/** Trapezoidal state-variable filter; g = tan(pi f / fs), k = 1/Q. */
static SvfOut svf(double x, double g, double k, double& s1, double& s2) noexcept {
    const double v1 = (s1 + g * (x - s2)) / (1.0 + g * (g + k)), v2 = s2 + g * v1;
    s1 = 2.0 * v1 - s1;
    s2 = 2.0 * v2 - s2;
    return { v2, v1 };
}

static void ramp(std::initializer_list<std::pair<LinearSmoother*, double>> set, bool snap) noexcept {
    for (const auto& [s, v] : set) { s->setTarget(static_cast<float>(v)); if (snap) s->setImmediate(s->target()); }
}

// --- NoteFollower -------------------------------------------------------------
static constexpr double kFundamentalQ = 1.5;
static constexpr double kClear = 0.18, kPlausible = 0.40; // mismatch between two periods, 0 = identical

void NoteFollower::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    decimate_ = std::max(1, static_cast<int>(std::lround(sr_ / 3000.0)));
    slowRate_ = sr_ / decimate_;
    for (int i = 0; i < 2; ++i) anti_[static_cast<size_t>(i)].setCoeffs(designBiquad(FilterType::HighCut, 650.0, butterworthQ(2, i), 0.0, sr_));
    glide_ = rate(0.004, sr_);
    rise_ = rate(0.004, sr_);
    fall_ = rate(0.030, sr_);
    average_ = rate(0.012, sr_);
    pull_ = rate(0.002, sr_);
    reset();
}

void NoteFollower::reset() noexcept {
    for (auto& a : anti_) a.reset();
    history_ = {};
    bands_ = {};
    count_ = pos_ = since_ = 0;
    target_ = now_ = 80.0;
    g_[0] = g_[1] = 0.0;
    phase_ = level_ = voiced_ = power_ = 0.0;
    hears_ = false;
}

// Autocorrelation-type difference function with cumulative normalisation (de Cheveigne & Kawahara, 2002).
void NoteFollower::detect() noexcept {
    std::array<double, kWindow + kMaxLag> x;
    for (size_t i = 0; i < x.size(); ++i) x[i] = history_[(static_cast<size_t>(pos_) + kHistory - x.size() + i) % kHistory];
    double energy = 0.0;
    for (double v : x) energy += v * v;
    if (energy < 1e-7 * static_cast<double>(x.size())) { hears_ = false; return; } // below about -70 dBFS
    const int shortest = std::max(2, static_cast<int>(slowRate_ / kHighest)), longest = std::min(kMaxLag - 1, static_cast<int>(slowRate_ / kLowest) + 1);
    std::array<double, kMaxLag> d{};
    double sum = 0.0;
    d[0] = 1.0;
    for (int lag = 1; lag <= longest; ++lag) {
        double acc = 0.0;
        for (int i = 0; i < kWindow; ++i) { const double e = x[static_cast<size_t>(kMaxLag + i)] - x[static_cast<size_t>(kMaxLag + i - lag)]; acc += e * e; }
        sum += acc;
        d[static_cast<size_t>(lag)] = sum > 0.0 ? acc * lag / sum : 1.0;
    }
    int best = -1, closest = shortest;
    for (int lag = shortest; lag < longest; ++lag) {
        if (d[static_cast<size_t>(lag)] < d[static_cast<size_t>(closest)]) closest = lag;
        if (d[static_cast<size_t>(lag)] > kClear) continue;
        while (lag + 1 < longest && d[static_cast<size_t>(lag + 1)] < d[static_cast<size_t>(lag)]) ++lag;
        best = lag;
        break;
    }
    if (best < 0 && d[static_cast<size_t>(closest)] < kPlausible) best = closest; // fast playing, or an amplifier in the recording
    hears_ = best > 0;
    if (!hears_) return;
    const double a = d[static_cast<size_t>(best - 1)], b = d[static_cast<size_t>(best)], c = d[static_cast<size_t>(best + 1)];
    const double bend = a - 2.0 * b + c;
    target_ = slowRate_ / (best + (bend > 1e-12 ? std::clamp(0.5 * (a - c) / bend, -0.5, 0.5) : 0.0));
}

void NoteFollower::push(double x) noexcept {
    float f = static_cast<float>(x);
    for (auto& a : anti_) f = a.process(f);
    if (++count_ >= decimate_) {
        count_ = 0;
        history_[static_cast<size_t>(pos_)] = f;
        pos_ = (pos_ + 1) % kHistory;
        if (++since_ >= 16) { since_ = 0; detect(); }
    }
    if ((count_ & 7) == 0) { // the tuning moves slowly
        now_ += (1.0 - std::pow(1.0 - glide_, 8.0)) * (target_ - now_);
        g_[0] = std::tan(kPi * std::min(0.45, 1.25 * now_ / sr_));
        g_[1] = std::tan(kPi * now_ / sr_);
    }
    double v = svf(x, g_[0], 1.4, bands_[0].s1, bands_[0].s2).low;
    v = svf(v, g_[0], 1.4, bands_[1].s1, bands_[1].s2).low;
    const auto o = svf(v, g_[1], 1.0 / kFundamentalQ, bands_[2].s1, bands_[2].s2); // band and low are a quarter cycle apart
    const double fundamental = std::sqrt(o.low * o.low + o.band * o.band) * (1.0 / kFundamentalQ) * 1.38; // 1.38 makes up for the two low-passes at the note
    // Through a small or miked amplifier the fundamental can be 20 dB below its harmonics. The whole low
    // end then sets the level, and the phase runs on at the pitch found instead of following the harmonics.
    power_ += average_ * (static_cast<double>(f) * f - power_);
    const double whole = std::sqrt(2.0 * power_);
    level_ = std::max(fundamental, 0.5 * whole);
    double lag = std::atan2(o.low, o.band) / kTwoPi - phase_;
    lag -= std::round(lag);
    const double trust = std::min(1.0, 3.0 * fundamental / (whole + 1e-9));
    phase_ += increment() + pull_ * trust * trust * lag;
    phase_ -= 2.0 * std::floor(phase_ * 0.5);
    const double open = hears_ ? 1.0 : 0.0;
    voiced_ += (open > voiced_ ? rise_ : fall_) * (open - voiced_);
}

// --- Octaver --------------------------------------------------------------------
void Octaver::prepare(double sampleRate) noexcept {
    active_.prepare(sampleRate, 0.020);
    for (auto* s : { &sub_, &up_, &dry_, &tone_ }) s->prepare(sampleRate, 0.030);
    lowRate_ = 1.0 - std::exp(-kTwoPi * 900.0 / sampleRate);
    highRate_ = 1.0 - std::exp(-kTwoPi * 20.0 / sampleRate);
}

void Octaver::reset(bool on) noexcept { active_.setImmediate(on ? 1.0f : 0.0f); low_ = high_ = 0.0; shape_.reset(); snap_ = true; }

void Octaver::process(double* x, const double* phase, const double* level, int n, bool on, double sub, double up, double dry, double tone) noexcept {
    active_.setTarget(on ? 1.0f : 0.0f);
    ramp({ { &sub_, sub * 0.2 }, { &up_, up * 0.2 }, { &dry_, dry * 0.1 }, { &tone_, tone * 0.1 } }, snap_);
    snap_ = false;
    if (!on && !active_.isSmoothing()) return;
    for (int i = 0; i < n; ++i) {
        const double a = level[i], t = tone_.next();
        // Half the phase is the octave below; Tone turns its sine towards a square.
        const double sine = std::cos(kPi * phase[i]);
        const double square = shape_.process(sine, 0.25, 0.25) * 3.4;
        low_ += lowRate_ * (sine + t * (square - sine) - low_);
        const double octaveUp = std::cos(2.0 * kTwoPi * phase[i]) + 0.4 * t * std::cos(4.0 * kTwoPi * phase[i]);
        double wet = a * (sub_.next() * low_ + up_.next() * octaveUp);
        high_ += highRate_ * (wet - high_);
        const double y = dry_.next() * x[i] + wet - high_;
        x[i] += smooth(active_.next()) * (y - x[i]);
    }
}

// --- BassSynth -------------------------------------------------------------------
void BassSynth::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    active_.prepare(sr_, 0.020);
    for (auto* s : { &cutoff_, &sense_, &resonance_, &mix_ }) s->prepare(sr_, 0.030);
    attack_ = rate(0.003, sr_);
    release_ = rate(0.120, sr_);
    pull_ = rate(0.004, sr_);
}

void BassSynth::reset(bool on, int type) noexcept { type_ = type; active_.setImmediate(on ? 1.0f : 0.0f); osc_ = env_ = s1_ = s2_ = 0.0; snap_ = true; }

/** Band-limited step of a falling or rising edge at t = 0 (two-sample polynomial). */
static double blep(double t, double dt) noexcept {
    if (t < dt) { const double u = t / dt; return u + u - u * u - 1.0; }
    if (t > 1.0 - dt) { const double u = (t - 1.0) / dt; return u * u + u + u + 1.0; }
    return 0.0;
}
static double saw(double t, double dt) noexcept { return 2.0 * t - 1.0 - blep(t, dt); }
static double square(double t, double dt) noexcept { const double u = t < 0.5 ? t + 0.5 : t - 0.5; return (t < 0.5 ? 1.0 : -1.0) + blep(t, dt) - blep(u, dt); }

void BassSynth::process(double* x, const double* key, const double* phase, const double* level, const double* increment, int n, bool on, int type,
                        double cutoff, double sense, double resonance, double mix) noexcept {
    if (!active_.isSmoothing() && active_.current() <= 0.0f) {
        if (!on) { env_ = s1_ = s2_ = 0.0; return; }
        type_ = type;
    }
    active_.setTarget(on && type == type_ ? 1.0f : 0.0f);
    ramp({ { &cutoff_, std::log2(cutoff) }, { &sense_, sense * 0.6 }, { &resonance_, resonance * 0.1 }, { &mix_, mix * 0.1 } }, snap_);
    if (snap_) osc_ = phase[0];
    snap_ = false;
    for (int i = 0; i < n; ++i) {
        const double a = std::fabs(key[i]);
        env_ += (a > env_ ? attack_ : release_) * (a - env_);
        // The oscillator runs freely at the pitch of the note and is pulled towards its phase.
        double lag = phase[i] - osc_;
        lag -= 2.0 * std::round(lag * 0.5);
        const double dt = std::max(1e-5, increment[i]);
        osc_ += dt + std::clamp(pull_ * lag, -0.5 * dt, 0.5 * dt);
        osc_ -= 2.0 * std::floor(osc_ * 0.5);
        const double cycle = osc_ - std::floor(osc_), half = osc_ * 0.5;
        double v = 0.0;
        switch (static_cast<SynthType>(type_)) {
            case SynthType::Saw: v = 0.9 * saw(cycle, dt); break;
            case SynthType::Square: v = 0.7 * square(cycle, dt); break;
            case SynthType::SubSaw: v = 0.9 * saw(half, 0.5 * dt); break;
            default: v = 0.55 * saw(cycle, dt) + 0.45 * square(half, 0.5 * dt); break;
        }
        const double open = std::min(1.0, 4.0 * env_);
        const double hz = std::min(0.4 * sr_, std::exp2(static_cast<double>(cutoff_.next()) + sense_.next() * open));
        const double k = 1.6 - 1.45 * resonance_.next();
        const double y = svf(v * level[i] * 1.8, std::tan(kPi * hz / sr_), k, s1_, s2_).low;
        x[i] += smooth(active_.next()) * mix_.next() * (y - x[i]);
    }
}

// --- EnvelopeFilter ----------------------------------------------------------------
void EnvelopeFilter::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    active_.prepare(sr_, 0.020);
    for (auto* s : { &hz_, &sense_, &resonance_, &mix_ }) s->prepare(sr_, 0.030);
    attack_ = rate(0.006, sr_);
    release_ = rate(0.150, sr_);
}

void EnvelopeFilter::reset(bool on, int type) noexcept { type_ = type; active_.setImmediate(on ? 1.0f : 0.0f); env_ = s1_ = s2_ = 0.0; snap_ = true; }

void EnvelopeFilter::process(double* x, const double* key, int n, bool on, int type, double hz, double sense, double resonance, double mix) noexcept {
    if (!active_.isSmoothing() && active_.current() <= 0.0f) {
        if (!on) { env_ = s1_ = s2_ = 0.0; return; }
        type_ = type;
    }
    active_.setTarget(on && type == type_ ? 1.0f : 0.0f);
    ramp({ { &hz_, std::log2(hz) }, { &sense_, sense * 0.5 }, { &resonance_, resonance * 0.1 }, { &mix_, mix * 0.1 } }, snap_);
    snap_ = false;
    const auto kind = static_cast<FilterFxType>(type_);
    for (int i = 0; i < n; ++i) {
        const double a = std::fabs(key[i]);
        env_ += (a > env_ ? attack_ : release_) * (a - env_);
        const double open = std::min(1.0, 4.5 * env_), octaves = sense_.next();
        // "Down" starts open and closes with the playing.
        const double move = kind == FilterFxType::LowDown ? octaves * (1.0 - open) : octaves * open;
        const double f = std::clamp(std::exp2(static_cast<double>(hz_.next()) + move), 30.0, std::min(9000.0, 0.4 * sr_));
        const double k = 1.5 - 1.32 * resonance_.next();
        const auto o = svf(x[i], std::tan(kPi * f / sr_), k, s1_, s2_);
        const double y = kind == FilterFxType::BandUp ? 1.5 * std::sqrt(k) * o.band + 0.35 * o.low : o.low * (0.6 + 0.4 * k);
        x[i] += smooth(active_.next()) * mix_.next() * (y - x[i]);
    }
}

// --- LowSplit ------------------------------------------------------------------------
void LowSplit::split(float* const* ch, int nch, int n, double hz) noexcept {
    keep_.setTarget(hz > 0.0 ? 1.0f : 0.0f);
    if (hz > 0.0) high_ = designBiquad(FilterType::LowCut, hz, 0.7071, 0.0, sr_);
    if (snap_) { keep_.setImmediate(keep_.target()); snap_ = false; }
    for (int i = 0; i < n; ++i) {
        const double keep = keep_.next();
        for (int c = 0; c < nch; ++c) {
            auto& z = z_[static_cast<size_t>(c)];
            const double x = ch[c][i], y = high_.b0 * x + z[0]; // the effect gets the steep high-pass, the rest stays dry
            z[0] = high_.b1 * x - high_.a1 * y + z[1];
            z[1] = high_.b2 * x - high_.a2 * y;
            const float low = static_cast<float>(keep * (x - y));
            low_[static_cast<size_t>(c)][static_cast<size_t>(i)] = low;
            ch[c][i] -= low;
        }
    }
}

void LowSplit::join(float* const* ch, int nch, int n) const noexcept {
    for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) ch[c][i] += low_[static_cast<size_t>(c)][static_cast<size_t>(i)];
}

} // namespace nightrig::pedals
