#include "nightrig/drumfx/HitLayer.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::drumfx {

static double rate(double seconds, double fs) noexcept { return 1.0 - std::exp(-1.0 / (seconds * fs)); }
static double lowpass(double hz, double fs) noexcept { return 1.0 - std::exp(-kTwoPi * std::min(hz, 0.45 * fs) / fs); }

// --- Detector -----------------------------------------------------------------
/** Share of a trapezoidal one-pole lowpass: unlike exp(), the same curve at every sample rate. */
static double share(double hz, double fs) noexcept { const double g = std::tan(kPi * std::min(hz / fs, 0.45)); return g / (1.0 + g); }

void HitDetector::prepare(double sampleRate) noexcept {
    cut_ = { share(15.0, sampleRate), share(600.0, sampleRate), share(150.0, sampleRate), share(1000.0, sampleRate), share(5000.0, sampleRate) };
    up_ = rate(0.0003, sampleRate); down_ = rate(0.040, sampleRate);
    follow_ = rate(0.008, sampleRate); settle_ = rate(0.010, sampleRate); forget_ = rate(0.100, sampleRate);
    turn_ = kTwoPi / sampleRate; lowCut_ = share(90.0, sampleRate);
    const auto samples = [&](double seconds) { return std::max(1, static_cast<int>(seconds * sampleRate)); };
    step_ = std::min(samples(0.00025), 160);
    back_ = std::min(samples(0.0015), static_cast<int>(past_.size()) - 2);
    skip_ = samples(0.0015); window_ = samples(0.003); later_ = samples(0.0050);
    rest_ = samples(0.055); watch_ = samples(0.012);
    reset();
}

void HitDetector::reset() noexcept {
    z_ = {}; level_ = {}; before_ = {}; lately_ = {}; past_ = {}; fresh_ = {}; sums_ = {}; first_ = {};
    at_ = 0; age_ = -1;
    deepEnergy_ = deepSpeed_ = noiseEnergy_ = noiseBefore_ = swingBefore_ = ringX_ = ringY_ = strength_ = peak_ = 0.0;
    quiet_ = track_ = 0;
}

HitDetector::Reading HitDetector::reading() const noexcept {
    const auto rms = [&](double sum) { return std::sqrt(std::max(0.0, sum / window_)); };
    // Teager energy of a sine: (amplitude * sin w)^2 at any phase; that of its slope is larger by (2 sin(w/2))^2.
    const double w = sums_.swing > 0.0 && sums_.swingFast > 0.0 ? 2.0 * std::asin(std::min(1.0, 0.5 * std::sqrt(sums_.swingFast / sums_.swing))) : 0.0;
    return { rms(sums_.all), rms(sums_.deep), rms(sums_.low), rms(sums_.body), rms(sums_.noise - window_ * noiseBefore_), swingBefore_, w / (turn_ * step_) };
}

/** A snare is noisy, a hat is nothing but noise. A kick is not; it is low, or becomes lower while a tom keeps its note.
    What the first window leaves open is decided in the second one, when the click of a kick is over. */
HitDetector::Verdict HitDetector::judge(HitFocus focus, const Reading& now, const Reading* before) noexcept {
    if (focus == HitFocus::Kick && now.deep < 0.55 * now.swing) return Verdict::No; // only the drum before, which never dies away quite like a sine
    const bool deepUnderNoise = now.noise > 0.06 * now.deep && now.low > 0.5 * now.body + 0.9 * now.noise; // a kick together with a snare or a hat
    if (before != nullptr) {
        if (focus == HitFocus::Snare) return now.noise > 0.15 * now.body && now.hz > 160.0 ? Verdict::Yes : Verdict::No;
        return deepUnderNoise || (now.noise < 0.2 * now.body && (now.hz < 150.0 || now.hz < 0.95 * before->hz)) ? Verdict::Yes : Verdict::No;
    }
    if (now.noise > now.deep || now.deep < 0.2 * now.all) return Verdict::No;
    if (now.deep > 2.5 * now.all) return Verdict::No; // the drum before was cut off: only its missing swing is left
    if (focus == HitFocus::Snare) {
        if (now.noise > 0.25 * now.deep && now.hz > 180.0) return Verdict::Yes;
        return now.noise > 0.12 * now.body ? Verdict::Later : Verdict::No;
    }
    return deepUnderNoise || (now.noise < 0.1 * now.deep && now.hz < 165.0) ? Verdict::Yes : Verdict::Later;
}

void HitDetector::listen(double deep, const std::array<double, kBands>& band) noexcept {
    const auto fresh = [&](int ago) { return fresh_[(at_ - static_cast<unsigned>(ago)) % fresh_.size()]; };
    const double y0 = deep, y1 = fresh(step_), y2 = fresh(2 * step_), y3 = fresh(3 * step_);
    const double d0 = y0 - y1, d1 = y1 - y2, d2 = y2 - y3;
    sums_.all += band[All] * band[All]; sums_.noise += band[Noise] * band[Noise]; sums_.deep += deep * deep;
    sums_.low += low_ * low_; sums_.body += body_ * body_;
    sums_.swing += y1 * y1 - y0 * y2; sums_.swingFast += d1 * d1 - d0 * d2;
}

bool HitDetector::process(double x, HitFocus focus, double threshold) noexcept {
    size_t used = 0;
    const auto pole = [&](double v, double a) { auto& z = z_[used++]; const double d = a * (v - z), y = z + d; z = y + d; return y; };
    const auto low = [&](double v, double a) { return pole(pole(v, a), a); };
    const auto high = [&](double v, double a) { v -= pole(v, a); return v - pole(v, a); };
    x -= pole(x, cut_[0]); // no direct current
    const double deep = low(x, cut_[1]);
    const std::array<double, kBands> band{ x, high(deep, cut_[2]), low(high(x, cut_[3]), cut_[4]) };
    for (size_t b = 0; b < level_.size(); ++b) {
        const double v = std::fabs(band[b]);
        level_[b] += (v > level_[b] ? up_ : down_) * (v - level_[b]);
        before_[b] = std::min(level_[b], before_[b] + follow_ * (level_[b] - before_[b]));
        lately_[b] = std::max(before_[b], lately_[b] * (1.0 - forget_));
    }
    const auto rises = [&](size_t b) { return level_[b] > 1.7 * (b == All ? before_[b] : lately_[b]) && level_[b] > 0.08 * level_[All]; };
    const bool onset = quiet_ == 0 && age_ < 0 && level_[All] > threshold
                       && (rises(All) || rises(Body) || rises(Noise)); // over a ringing kick the next hit shows above the low end first
    if (quiet_ > 0) --quiet_;
    if (track_ > 0) { --track_; strength_ = std::max(strength_, level_[All]); }
    const auto past = [&](int ago) { return past_[(at_ - static_cast<unsigned>(ago)) % past_.size()]; };
    bool hit = false;
    if (onset) {
        peak_ = level_[All];
        if (focus == HitFocus::All) hit = true;
        else {
            age_ = 0; sums_ = {}; fresh_ = {}; split_ = {}; noiseBefore_ = noiseEnergy_; swingBefore_ = std::sqrt(deepEnergy_);
            // The drum before still swings, slower than this decision takes. It goes on as a sine from a moment before
            // the onset, which is noticed late; only what differs from that sine belongs to the new hit.
            const double w = std::clamp(std::sqrt(deepSpeed_ / (deepEnergy_ + 1e-20)), 30.0 * turn_, 250.0 * turn_);
            const double x0 = past(back_), y0 = (past(back_) - past(back_ + 1)) / w, c = std::cos(w * back_), sn = std::sin(w * back_);
            ringX_ = x0 * c + y0 * sn; ringY_ = y0 * c - x0 * sn;
            ringCos_ = std::cos(w); ringSin_ = std::sin(w);
        }
    }
    const double slope = deep - past(1);
    deepEnergy_ += settle_ * (deep * deep - deepEnergy_); deepSpeed_ += settle_ * (slope * slope - deepSpeed_);
    noiseEnergy_ += settle_ * (band[Noise] * band[Noise] - noiseEnergy_);
    if (age_ >= 0) {
        peak_ = std::max(peak_, level_[All]);
        const double fresh = deep - ringX_, next = ringX_ * ringCos_ + ringY_ * ringSin_;
        ringY_ = ringY_ * ringCos_ - ringX_ * ringSin_; ringX_ = next;
        fresh_[at_ % fresh_.size()] = fresh;
        used = 0;
        const auto split = [&](double v, double a) { auto& z = split_[used++]; const double d = a * (v - z), y = z + d; z = y + d; return y; };
        low_ = split(split(fresh, lowCut_), lowCut_);                          // below 90 Hz
        body_ = fresh - split(fresh, cut_[2]); body_ -= split(body_, cut_[2]); // above 150 Hz
        const bool second = age_ >= later_;
        const int start = second ? later_ : skip_;
        if (age_ >= start && age_ < start + window_) listen(fresh, band);
        if (++age_ == start + window_) {
            const Reading now = reading();
            const auto verdict = judge(focus, now, second ? &first_ : nullptr);
            hit = verdict == Verdict::Yes;
            if (verdict != Verdict::Later) age_ = -1;
            first_ = now; sums_ = {};
            quiet_ = rest_ / 5; // not this drum: look again soon
        }
    }
    past_[at_++ % past_.size()] = deep;
    if (hit) { strength_ = peak_; track_ = watch_; quiet_ = rest_; }
    return hit;
}

// --- Layer --------------------------------------------------------------------
struct SoundData { double hz, level, decayScale; };
static constexpr SoundData kSounds[] = {
    { 48.0, 1.15, 1.0 },   // Sub Boom
    { 55.0, 1.30, 0.7 },   // Kick Punch
    { 185.0, 1.05, 1.0 },  // Snare Crack
    { 1100.0, 1.70, 1.0 }, // Clap
    { 44.0, 1.05, 1.0 },   // Long Bass
    { 95.0, 1.30, 1.0 },   // Electro Tom
};

void HitLayer::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    detector_.prepare(sr_);
    active_.prepare(sr_, 0.015);
    level_.prepare(sr_, 0.030);
    direct_.prepare(sr_, 0.030);
    gainRate_ = rate(0.0007, sr_);
    crackHigh_ = lowpass(1800.0, sr_);
}

void HitLayer::reset(bool on) noexcept {
    detector_.reset();
    for (auto& v : voices_) v = Voice{};
    active_.setImmediate(on ? 1.0f : 0.0f);
    seed_ = 1; next_ = hits_ = 0;
    snap_ = true;
}

double HitLayer::render(Voice& v) noexcept {
    const double t = v.time, dt = 1.0 / sr_;
    v.time += dt;
    const double fall = std::exp(-6.9078 * t / v.decay); // 60 dB per decay time
    const auto osc = [&](double hz) { v.phase += hz * dt; if (v.phase >= 1.0) v.phase -= 1.0; return std::sin(kTwoPi * v.phase); };
    double y = 0.0;
    switch (static_cast<HitSound>(v.sound)) {
        case HitSound::SubBoom: y = osc(v.hz * (1.0 + 1.2 * std::exp(-t / 0.022))) * fall; break;
        case HitSound::KickPunch: {
            y = osc(v.hz * (1.0 + 5.0 * std::exp(-t / 0.009) + 0.8 * std::exp(-t / 0.045))) * fall;
            v.low += clapLow_ * (noise() - v.low);
            y = 0.9 * y + 0.5 * v.low * std::exp(-t / 0.003);
            break;
        }
        case HitSound::SnareCrack: {
            const double bend = 1.0 + 0.5 * std::exp(-t / 0.008);
            const double shell = osc(v.hz * bend);
            v.phase2 += 1.59 * v.hz * bend * dt; if (v.phase2 >= 1.0) v.phase2 -= 1.0;
            const double w = noise();
            v.high += crackHigh_ * (w - v.high);
            y = (0.55 * shell + 0.35 * std::sin(kTwoPi * v.phase2)) * std::exp(-t / 0.035) + 0.75 * (w - v.high) * fall;
            break;
        }
        case HitSound::Clap: { // three quick claps, then the tail
            double w = noise();
            v.high += clapHigh_ * (w - v.high); w -= v.high;
            v.high2 += clapHigh_ * (w - v.high2); w -= v.high2;
            v.low += clapLow_ * (w - v.low);
            const double since = t < 0.030 ? std::fmod(t, 0.010) : t - 0.030;
            y = 1.9 * v.low * (t < 0.030 ? std::exp(-since / 0.0035) : std::exp(-6.9078 * since / v.decay));
            break;
        }
        case HitSound::LongBass: {
            const double s = osc(v.hz * (1.0 + 2.0 * std::exp(-t / 0.012)));
            y = (1.15 * s + 0.35 * s * s * s * s * s - 0.35 * s * s * s) * fall; // polynomial colour up to the fifth harmonic
            break;
        }
        case HitSound::ElectroTom:
        case HitSound::kCount:
        default: y = osc(v.hz * (1.0 + 1.1 * std::exp(-t / 0.090))) * fall; break;
    }
    if (t > lengthOf(v)) v.active = false;
    return y * std::min(1.0, t / 0.0004) * kSounds[v.sound].level;
}

double HitLayer::ringSeconds() const noexcept {
    double left = 0.0;
    for (const auto& v : voices_) if (v.active) left = std::max(left, lengthOf(v) - v.time);
    return left;
}

void HitLayer::process(const double* key, float* const* ch, int nch, int n, bool on, const Settings& s) noexcept {
    if (!on && !active_.isSmoothing() && active_.current() <= 0.0f) { snap_ = true; for (auto& v : voices_) v.active = false; detector_.reset(); return; }
    active_.setTarget(on ? 1.0f : 0.0f);
    level_.setTarget(static_cast<float>(s.level <= 0.0 ? 0.0 : dbToGain((s.level - 5.0) * 4.0)));
    direct_.setTarget(static_cast<float>(s.direct));
    if (snap_) { level_.setImmediate(level_.target()); direct_.setImmediate(direct_.target()); snap_ = false; }
    const double threshold = dbToGain(-6.0 - 4.5 * s.sense), pitch = std::pow(2.0, s.tune / 12.0);
    clapHigh_ = lowpass(700.0 * pitch, sr_); clapLow_ = lowpass(2600.0 * pitch, sr_);
    const double fadeStep = 1.0 / (0.004 * sr_);
    for (int i = 0; i < n; ++i) {
        if (detector_.process(key[i], static_cast<HitFocus>(s.focus), threshold) && on) {
            next_ = (next_ + 1) % static_cast<int>(voices_.size());
            auto& v = voices_[static_cast<size_t>(next_)];
            v = Voice{};
            v.sound = s.sound; v.active = true;
            v.hz = kSounds[s.sound].hz * pitch;
            v.decay = std::max(0.01, s.decayMs * 0.001 * kSounds[s.sound].decayScale);
            v.gain = detector_.strength();
            ++hits_;
        }
        double y = 0.0;
        for (size_t k = 0; k < voices_.size(); ++k) {
            auto& v = voices_[k];
            if (!v.active) continue;
            if (static_cast<int>(k) == next_) v.gain += gainRate_ * (detector_.strength() - v.gain);
            else if ((v.fade -= fadeStep) <= 0.0) { v.active = false; continue; } // a new hit cuts the one before
            y += v.gain * v.fade * render(v);
        }
        const double act = active_.next(), add = act * level_.next() * y, keep = 1.0 + act * (direct_.next() - 1.0);
        for (int c = 0; c < nch; ++c) ch[c][i] = static_cast<float>(keep * ch[c][i] + add);
    }
}

// --- Reverb gate ----------------------------------------------------------------
void ReverbGate::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    detector_.prepare(sr_);
    gated_.prepare(sr_, 0.030);
    recentDown_ = rate(1.5, sr_);
}

void ReverbGate::reset(bool gated) noexcept {
    detector_.reset();
    gated_.setImmediate(gated ? 1.0f : 0.0f);
    recent_ = position_ = 0.0;
    hold_ = track_ = 0;
}

void ReverbGate::process(const double* key, float* gain, int n, bool gated, double holdMs) noexcept {
    gated_.setTarget(gated ? 1.0f : 0.0f);
    const double openStep = 1.0 / (0.004 * sr_), closeStep = 1.0 / (0.045 * sr_);
    for (int i = 0; i < n; ++i) {
        recent_ += recentDown_ * (0.0 - recent_);
        if (detector_.process(key[i], HitFocus::All, 0.01)) track_ = static_cast<int>(0.012 * sr_);
        if (track_ > 0) {
            --track_;
            const double s = detector_.strength();
            if (s > 0.4 * recent_) hold_ = static_cast<int>(holdMs * 0.001 * sr_);
            recent_ = std::max(recent_, s);
        }
        if (hold_ > 0) --hold_;
        position_ = std::clamp(position_ + (hold_ > 0 ? openStep : -closeStep), 0.0, 1.0);
        const double shut = position_ * position_ * (3.0 - 2.0 * position_), g = gated_.next();
        gain[i] = static_cast<float>(1.0 + g * (shut - 1.0));
    }
}

} // namespace nightrig::drumfx
