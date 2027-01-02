#include "nightrig/acousticfx/BodyFx.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::acousticfx {

static double rate(double seconds, double fs) noexcept { return 1.0 - std::exp(-1.0 / (seconds * fs)); }
static double warp(double hz, double fs) noexcept { return std::tan(kPi * std::min(hz, 0.45 * fs) / fs); }

bool SwitchFade::update(bool on, int type, int n, bool& fresh) noexcept {
    fresh = false;
    if (!fade_.isSmoothing() && fade_.current() <= 0.0f) {
        if (!on) { warm_ = 0; return false; }
        if (warm_ <= 0 || type != type_) { fresh = true; type_ = type; warm_ = warmLength_ + 1; }
        warm_ -= n;
        if (warm_ > 0) return true;     // runs unheard
        warm_ = 0;
        fade_.setTarget(1.0f);
        return true;
    }
    fade_.setTarget(on && type == type_ ? 1.0f : 0.0f);
    return true;
}

// --- Bodies -------------------------------------------------------------------
// The lowest resonances of each body are placed by hand after published measurements of typical
// instruments (air and first plate modes, bridge hill, bell cut-off); the dense field above is
// generated around a broad hill. Every value is rounded and none belongs to one particular instrument.
struct BodyData {
    const char* name;
    struct { double hz, q, db; } low[5];
    double denseFrom, denseTo, denseQ;   // range and sharpness of the generated resonances
    double hillHz, hillOctaves, hillDb;  // where the field is strongest
};
static constexpr BodyData kBodies[kNumBodies] = {
    { "Steel-String Box", { { 102, 14, 2 }, { 196, 18, 4 }, { 236, 20, 1 }, { 390, 22, -2 }, { 560, 24, -2 } }, 700, 9000, 14, 2600, 1.6, 2 },
    { "Nylon-String Box", { { 98, 13, 3 }, { 188, 16, 4 }, { 225, 20, 1 }, { 310, 20, 0 }, { 440, 22, -2 } }, 560, 6500, 13, 1400, 1.4, 1 },
    { "Mandolin Box", { { 215, 14, 2 }, { 345, 16, 3 }, { 440, 18, 1 }, { 700, 18, 0 }, { 960, 20, -1 } }, 1200, 10000, 14, 3200, 1.3, 3 },
    { "Banjo Head", { { 280, 7, 1 }, { 460, 8, 3 }, { 640, 9, 3 }, { 840, 10, 3 }, { 1080, 10, 3 } }, 1350, 9000, 9, 2300, 1.2, 4 },
    { "Harp Board", { { 145, 16, 1 }, { 172, 18, 2 }, { 240, 20, 2 }, { 330, 20, 1 }, { 480, 22, 0 } }, 620, 8000, 12, 1800, 1.8, 0 },
    { "Dulcimer Box", { { 130, 16, 1 }, { 205, 18, 3 }, { 300, 20, 2 }, { 420, 22, 1 }, { 610, 24, 1 } }, 800, 10000, 18, 3000, 1.6, 3 },
    { "Violin Body", { { 275, 14, 3 }, { 405, 22, -2 }, { 460, 24, 4 }, { 540, 26, 4 }, { 700, 20, -2 } }, 850, 9000, 14, 2500, 1.0, 5 },
    { "Cello Body", { { 98, 12, 3 }, { 145, 16, 1 }, { 178, 20, 4 }, { 220, 22, 3 }, { 320, 20, -1 } }, 420, 6000, 13, 1500, 1.1, 4 },
    { "Brass Bell", { { 235, 5, -4 }, { 350, 5, -2 }, { 470, 5, 0 }, { 590, 5, 1 }, { 710, 5, 2 } }, 850, 8000, 5, 1500, 1.0, 4 },
    { "Reed Chamber", { { 180, 6, 0 }, { 320, 7, 1 }, { 510, 8, 2 }, { 760, 8, 2 }, { 1050, 8, 1 } }, 1300, 9000, 7, 2200, 1.2, 2 },
};
const char* bodyName(int type) noexcept { return kBodies[type].name; }

void BodyResonator::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    fade_.prepare(sr_, 0.0);
    for (auto* s : { &size_, &ring_, &mix_ }) s->prepare(sr_, 0.050);
}

void BodyResonator::reset(bool on, int type) noexcept {
    fade_.reset(on, type);
    select(type);
    state_ = {};
    snap_ = true;
}

void BodyResonator::select(int type) noexcept {
    const auto& b = kBodies[type];
    uint32_t seed = 77u + static_cast<uint32_t>(type);
    const auto random = [&seed] { seed = seed * 1664525u + 1013904223u; return static_cast<double>(seed >> 8) / 16777216.0; };
    constexpr int kLow = 5, kDense = kModes - kLow;
    for (int m = 0; m < kModes; ++m) {
        auto& mode = modes_[static_cast<size_t>(m)];
        if (m < kLow) mode = { b.low[m].hz, b.low[m].q, dbToGain(b.low[m].db) };
        else {
            const double t = (m - kLow + 0.7 * (random() - 0.5)) / (kDense - 1);
            const double hz = b.denseFrom * std::pow(b.denseTo / b.denseFrom, t);
            const double away = std::log2(hz / b.hillHz) / b.hillOctaves;
            mode = { hz, b.denseQ * (0.7 + 0.6 * random()), dbToGain(b.hillDb - 7.0 * std::min(3.0, away * away) + 4.0 * (random() - 0.5)) };
        }
        if (random() < 0.5) mode.gain = -mode.gain; // resonances are not in phase, so no two combs look alike
    }
}

void BodyResonator::process(double* const* ch, int nch, int n, bool on, int type, double size, double ring, double mix) noexcept {
    size_.setTarget(static_cast<float>(size)); ring_.setTarget(static_cast<float>(ring)); mix_.setTarget(static_cast<float>(mix));
    if (snap_) { for (auto* s : { &size_, &ring_, &mix_ }) s->setImmediate(s->target()); snap_ = false; }
    const double sizeNow = size_.skip(n), ringNow = ring_.skip(n);
    bool fresh = false;
    if (!fade_.update(on, type, n, fresh)) { mix_.skip(n); return; }
    if (fresh) { select(type); state_ = {}; }

    const double scale = std::exp2((5.0 - sizeNow) / 5.0), sharp = std::exp2((ringNow - 5.0) / 2.5);
    std::array<double, kModes> g, k, feed;
    double power = 0.0;
    for (size_t m = 0; m < modes_.size(); ++m) {
        const double hz = modes_[m].hz * scale, q = std::max(1.0, modes_[m].q * sharp);
        g[m] = warp(hz, sr_); k[m] = 1.0 / q;
        feed[m] = hz < 0.42 * sr_ ? modes_[m].gain * k[m] : 0.0;
        power += modes_[m].gain * modes_[m].gain / q;
    }
    const double level = 1.35 / std::sqrt(power * 1.57 / std::log(8000.0 / 80.0)); // as loud as the string over 80 Hz..8 kHz
    for (auto& f : feed) f *= level; // in front of the filters: Ring and Size then never step the output
    std::array<double, 64> dry, wet; // equal power: the body is not in phase with the string
    for (int i = 0; i < n; ++i) { const double b = 0.5 * kPi * fade_.next() * mix_.next(); dry[static_cast<size_t>(i)] = std::cos(b); wet[static_cast<size_t>(i)] = std::sin(b); }
    for (int c = 0; c < nch; ++c)
        for (int i = 0; i < n; ++i) {
            double y = 0.0;
            auto& state = state_[static_cast<size_t>(c)];
            for (size_t m = 0; m < modes_.size(); ++m) { state[m].tick(feed[m] * ch[c][i], g[m], k[m]); y += state[m].band; }
            ch[c][i] = dry[static_cast<size_t>(i)] * ch[c][i] + wet[static_cast<size_t>(i)] * y;
        }
}

// --- Mutes ----------------------------------------------------------------------
struct MuteData {
    const char* name;
    double highHz, lowHz, lowQ;          // band left when fully closed
    double hz1, q1, db1, hz2, q2, db2;   // resonances of the closed mute
    double trimDb;
};
static constexpr MuteData kMutes[kNumMutes] = {
    { "Straight Mute", 700, 9500, 0.9, 1900, 1.3, 9, 5200, 2.0, 6, 0.0 },
    { "Cup Mute", 330, 3000, 0.8, 900, 1.3, 8, 2300, 1.5, -5, 0.0 },
    { "Stem Mute", 900, 7500, 0.9, 1550, 4.0, 15, 3300, 4.0, 11, 0.0 },
    { "Bucket Mute", 60, 1500, 0.7, 380, 0.9, 3, 1000, 1.0, 0, 0.0 },
    { "Plunger", 220, 750, 2.6, 640, 2.0, 7, 2400, 1.5, -4, 0.0 },
    { "Bowed Sordino", 40, 2600, 0.6, 650, 1.0, 3, 2600, 1.2, -7, 0.0 },
    { "Practice Mute", 90, 1100, 0.6, 420, 1.2, 4, 1700, 1.2, -8, 0.0 },
};
const char* muteName(int type) noexcept { return kMutes[type].name; }

void Mute::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    fade_.prepare(sr_, 0.0);
    for (auto* s : { &close_, &motion_, &level_ }) s->prepare(sr_, 0.030);
    up_ = rate(0.012, sr_); down_ = rate(0.140, sr_);
}

void Mute::reset(bool on, int type) noexcept {
    fade_.reset(on, type);
    state_ = {};
    env_ = 0.0;
    snap_ = true;
}

Mute::Coeffs Mute::design(int type, double closed) const noexcept {
    const auto& m = kMutes[type];
    const auto between = [closed](double open, double shut) { return open * std::pow(shut / open, closed); };
    return { warp(between(15.0, m.highHz), sr_), warp(between(21000.0, m.lowHz), sr_), 1.0 / between(0.707, m.lowQ), warp(m.hz1, sr_), warp(m.hz2, sr_),
             dbToGain(closed * m.db1) - 1.0, dbToGain(closed * m.db2) - 1.0, dbToGain(closed * m.trimDb) };
}

void Mute::process(double* const* ch, int nch, int n, bool on, int type, double close, double motion, double level) noexcept {
    close_.setTarget(static_cast<float>(close)); motion_.setTarget(static_cast<float>(motion));
    level_.setTarget(static_cast<float>(dbToGain((level - 5.0) * 3.0)));
    if (snap_) for (auto* s : { &close_, &motion_, &level_ }) s->setImmediate(s->target());
    for (int i = 0; i < n; ++i) {
        double x = 0.0; for (int c = 0; c < nch; ++c) x = std::max(x, std::fabs(ch[c][i]));
        env_ += (x > env_ ? up_ : down_) * (x - env_);
    }
    const double loud = std::clamp((20.0 * std::log10(env_ + 1e-7) + 38.0) / 26.0, 0.0, 1.0); // -38 .. -12 dBFS
    closed_ = close_.skip(n) * (1.0 - motion_.skip(n) * loud);
    bool fresh = false;
    if (!fade_.update(on, type, n, fresh)) { level_.skip(n); snap_ = true; return; }
    if (fresh) { state_ = {}; snap_ = true; }
    const auto to = design(fade_.type(), closed_);
    if (snap_) { now_ = to; snap_ = false; }
    const double k1 = 1.0 / kMutes[fade_.type()].q1, k2 = 1.0 / kMutes[fade_.type()].q2, step = 1.0 / n;
    const auto from = now_;
    for (int i = 0; i < n; ++i) {
        const double t = (i + 1) * step;
        const auto at = [t](double a, double b) { return a + t * (b - a); };
        const double hi = at(from.high, to.high), lo = at(from.low, to.low), lk = at(from.lowK, to.lowK), g1 = at(from.gain1, to.gain1), g2 = at(from.gain2, to.gain2);
        const double gain = at(from.trim, to.trim) * level_.next(), blend = fade_.next();
        for (int c = 0; c < nch; ++c) {
            auto& s = state_[static_cast<size_t>(c)];
            double y = ch[c][i];
            s[0].tick(y, hi, 1.4142); y -= 1.4142 * s[0].band + s[0].low;
            s[1].tick(y, to.bell1, k1); y += g1 * k1 * s[1].band;
            s[2].tick(y, to.bell2, k2); y += g2 * k2 * s[2].band;
            s[3].tick(y, lo, lk); y = s[3].low;
            ch[c][i] += blend * (gain * y - ch[c][i]);
        }
    }
    now_ = to;
}

} // namespace nightrig::acousticfx
