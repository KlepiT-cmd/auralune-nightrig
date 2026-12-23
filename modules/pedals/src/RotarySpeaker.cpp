#include "nightrig/pedals/RotarySpeaker.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::pedals {

namespace {
constexpr double kSoundSpeed = 343.0;
/** One rotor as data: speeds in turns per second, time constants in seconds, radius in metres. */
struct RotorSpec { double slow, fast, speedUp, slowDown, radius, direction, focus, dark, bright; };
constexpr RotorSpec kHorn { 0.80, 6.70, 0.35, 0.50, 0.18, 1.0, 0.75, 1800.0, 9000.0 };
constexpr RotorSpec kDrum { 0.67, 5.70, 1.60, 1.30, 0.13, -1.0, 0.45, 450.0, 2500.0 };
double lowpass(double hz, double fs) noexcept { return 1.0 - std::exp(-kTwoPi * std::min(hz, 0.45 * fs) / fs); }
} // namespace

void RotarySpeaker::prepare(double sampleRate) {
    sr_ = sampleRate;
    for (auto* r : { &horn_, &drum_ }) r->line.prepare(static_cast<int>(0.004 * sr_) + 8);
    active_.prepare(sr_, 0.020);
    for (auto* s : { &hornGain_, &drumGain_, &distance_, &spread_ }) s->prepare(sr_, 0.050);
    for (auto& f : low_) f.setCoeffs(designBiquad(FilterType::HighCut, 800.0, 0.70710678, 0.0, sr_));
    for (auto& f : high_) f.setCoeffs(designBiquad(FilterType::LowCut, 800.0, 0.70710678, 0.0, sr_));
    hornPeak_.setCoeffs(designBiquad(FilterType::Bell, 2400.0, 0.8, 3.0, sr_));
    hornTop_.setCoeffs(designBiquad(FilterType::HighCut, 7500.0, 0.6, 0.0, sr_));
}

void RotarySpeaker::clear() noexcept {
    for (auto* r : { &horn_, &drum_ }) { r->line.clear(); r->shade = {}; r->phase = 0.0; }
    for (auto& f : low_) f.reset();
    for (auto& f : high_) f.reset();
    hornPeak_.reset(); hornTop_.reset();
}

static double targetSpeed(const RotorSpec& r, RotarySpeed s) noexcept { return s == RotarySpeed::Fast ? r.fast : s == RotarySpeed::Slow ? r.slow : 0.0; }

void RotarySpeaker::reset(bool on, RotarySpeed speed) noexcept {
    clear();
    active_.setImmediate(on ? 1.0f : 0.0f);
    horn_.hz = targetSpeed(kHorn, speed);
    drum_.hz = targetSpeed(kDrum, speed);
    warmUp_ = 0;
    snap_ = true;
}

void RotarySpeaker::process(float* const* ch, int nch, int n, bool on, const Settings& s) noexcept {
    const double hornTo = targetSpeed(kHorn, s.speed), drumTo = targetSpeed(kDrum, s.speed);
    // Equal power around the middle of the balance.
    hornGain_.setTarget(static_cast<float>(std::sqrt(2.0) * std::sin(0.5 * kPi * s.balance)));
    drumGain_.setTarget(static_cast<float>(std::sqrt(2.0) * std::cos(0.5 * kPi * s.balance)));
    distance_.setTarget(static_cast<float>(s.distance));
    spread_.setTarget(static_cast<float>(s.spread));
    if (snap_) { for (auto* p : { &hornGain_, &drumGain_, &distance_, &spread_ }) p->setImmediate(p->target()); snap_ = false; }
    if (!active_.isSmoothing() && active_.current() <= 0.0f) {
        if (!on) { warmUp_ = 0; horn_.hz = hornTo; drum_.hz = drumTo; return; } // a stopped unit starts at the chosen speed
        if (warmUp_ <= 0) { clear(); warmUp_ = static_cast<int>(0.008 * sr_); }
    }
    warmUp_ = std::max(0, warmUp_ - n);
    active_.setTarget(on && warmUp_ <= 0 ? 1.0f : 0.0f);

    const double stretch = std::pow(4.0, 1.0 - 2.0 * s.accel); // time constants x4 ... x1/4
    const auto pull = [&](const RotorSpec& r, double from, double to) { return 1.0 / (sr_ * stretch * (to > from ? r.speedUp : r.slowDown)); };
    const double hornPull = pull(kHorn, horn_.hz, hornTo), drumPull = pull(kDrum, drum_.hz, drumTo);
    const double hornDark = lowpass(kHorn.dark, sr_), hornBright = lowpass(kHorn.bright, sr_);
    const double drumDark = lowpass(kDrum.dark, sr_), drumBright = lowpass(kDrum.bright, sr_);

    for (int i = 0; i < n; ++i) {
        const float in = nch > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
        horn_.line.push(hornTop_.process(hornPeak_.process(high_[1].process(high_[0].process(in)))));
        drum_.line.push(low_[1].process(low_[0].process(in)));
        horn_.hz += hornPull * (hornTo - horn_.hz);
        drum_.hz += drumPull * (drumTo - drum_.hz);
        const double far = distance_.next(), angle = 0.25 * spread_.next(); // turns off the centre line
        const double hg = hornGain_.next(), dg = drumGain_.next();
        const float act = active_.next();
        const double metres = 0.35 + 1.0 * far;
        for (int c = 0; c < nch; ++c) {
            const double mic = nch > 1 ? (c == 0 ? -angle : angle) : 0.0;
            const auto hear = [&](Rotor& r, const RotorSpec& spec, double dark, double bright) {
                const double facing = std::cos(kTwoPi * (spec.direction * r.phase - mic)); // 1 = towards the microphone
                const double path = std::sqrt(metres * metres + spec.radius * spec.radius - 2.0 * metres * spec.radius * facing);
                const double nearest = metres - spec.radius;
                const double x = r.line.read(2.0 + (path - nearest) / kSoundSpeed * sr_);
                const double toward = 0.5 + 0.5 * facing;
                auto& z = r.shade[static_cast<size_t>(c)];
                z += (dark + (bright - dark) * toward) * (x - z);
                const double focus = spec.focus * (1.0 - 0.45 * far); // the room fills the gaps from further away
                return z * (1.0 - focus * (1.0 - toward)) * std::sqrt(nearest / path);
            };
            const double y = 1.72 * hg * hear(horn_, kHorn, hornDark, hornBright) + 1.39 * dg * hear(drum_, kDrum, drumDark, drumBright);
            ch[c][i] += act * (static_cast<float>(y) - ch[c][i]);
        }
        horn_.phase += horn_.hz / sr_; if (horn_.phase >= 1.0) horn_.phase -= 1.0;
        drum_.phase += drum_.hz / sr_; if (drum_.phase >= 1.0) drum_.phase -= 1.0;
    }
}

} // namespace nightrig::pedals
