#include "nightrig/vocalfx/VoiceFx.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::vocalfx {

static double rate(double seconds, double fs) noexcept { return 1.0 - std::exp(-1.0 / (seconds * fs)); }
static double smooth(double t) noexcept { return t * t * (3.0 - 2.0 * t); }
static double dryGain(double mix) noexcept { return std::min(1.0, 2.0 - 2.0 * mix); }
static double wetGain(double mix) noexcept { return std::min(1.0, 2.0 * mix); }

// --- Harmonies ----------------------------------------------------------------
/** Scale steps of each singer; 0 = silent. */
static constexpr std::array<std::array<int, Harmonies::kSingers>, static_cast<size_t>(HarmonyType::kCount)> kHarmonies = { {
    { 2, 0, 0 }, { -2, 0, 0 }, { 4, 0, 0 }, { 7, 0, 0 }, { -7, 0, 0 }, { 2, 4, 0 }, { 2, -2, 0 }, { 2, 4, -7 } } };

void Harmonies::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    active_.prepare(sr_, 0.030);
    level_.prepare(sr_, 0.030); spread_.prepare(sr_, 0.030);
    for (auto& g : gain_) g.prepare(sr_, 0.030);
}

void Harmonies::reset(bool on) noexcept {
    active_.setImmediate(on ? 1.0f : 0.0f);
    for (auto& h : heads_) h.reset();
    snap_ = true; ringing_ = 0;
}

bool Harmonies::process(const VoiceMemory& memory, const PitchTracker& tracker, double* const* out, int nch, int n, bool on, const Settings& s) noexcept {
    active_.setTarget(on ? 1.0f : 0.0f);
    level_.setTarget(static_cast<float>(s.level));
    const auto& steps = kHarmonies[static_cast<size_t>(s.type)];
    spread_.setTarget(static_cast<float>((steps[1] == 0 ? 0.5 : 0.9) * s.spread)); // a single singer stays nearer the middle
    for (size_t k = 0; k < steps.size(); ++k) gain_[k].setTarget(steps[k] != 0 ? 1.0f : 0.0f);
    if (snap_) { level_.setImmediate(level_.target()); spread_.setImmediate(spread_.target()); for (auto& g : gain_) g.setImmediate(g.target()); snap_ = false; }
    if (!on && !active_.isSmoothing()) { // silent, but heard for a moment longer: the tone filters behind have to ring out
        for (auto& h : heads_) h.reset();
        if (ringing_ <= 0) return false;
        ringing_ -= n;
        for (int c = 0; c < nch; ++c) std::fill_n(out[c], n, 0.0);
        return true;
    }
    ringing_ = static_cast<int>(0.050 * sr_);

    static constexpr double kLate[kSingers] = { 0.004, 0.009, 0.013 }, kCents[kSingers] = { 4.0, -5.0, 3.0 }, kSide[kSingers] = { -1.0, 1.0, 0.0 };
    std::array<std::array<double, kBlock>, kSingers> voice;
    std::array<bool, kSingers> sings{};
    for (size_t k = 0; k < steps.size(); ++k) {
        sings[k] = steps[k] != 0 || gain_[k].isSmoothing();
        if (!sings[k]) { heads_[k].reset(); continue; }
        PitchHead::Settings h;
        h.shift = 0.01 * kCents[k]; h.formant = s.formant * (steps[k] < -3 ? 0.94 : 1.0); h.steps = steps[k];
        h.correct = s.correct; h.key = s.key; h.scale = s.scale;
        double* mono[1] = { voice[k].data() };
        heads_[k].process(memory, tracker, n, static_cast<int>((PitchHead::kDelaySeconds + kLate[k]) * sr_), h, sr_, mono, 1);
    }
    for (int i = 0; i < n; ++i) {
        const double level = smooth(static_cast<double>(active_.next())) * static_cast<double>(level_.next()), spread = static_cast<double>(spread_.next());
        double sum[2] = {};
        for (size_t k = 0; k < steps.size(); ++k) {
            const double g = static_cast<double>(gain_[k].next());
            if (!sings[k]) continue;
            const double v = g * voice[k][static_cast<size_t>(i)], side = spread * kSide[k];
            sum[0] += v * (1.0 - side); sum[1] += v * (1.0 + side);
        }
        if (nch > 1) { out[0][i] = level * sum[0]; out[1][i] = level * sum[1]; }
        else out[0][i] = level * 0.5 * (sum[0] + sum[1]);
    }
    return true;
}

// --- Talking synth --------------------------------------------------------------
namespace {
struct Carrier { std::array<int, TalkingSynth::kOscillators> steps; std::array<float, TalkingSynth::kOscillators> gain; float noise, pulse; bool fixed; double glide; };
constexpr std::array<Carrier, static_cast<size_t>(RobotType::kCount)> kCarriers = { {
    { { 0, 0, -7, 0 }, { 0.5f, 0.5f, 0.35f, 0.0f }, 0.05f, 0.0f, false, 0.012 }, // Talking Synth: two saws and one an octave below
    { { 0, 0, 0, 0 }, { 0.9f, 0.0f, 0.0f, 0.0f }, 0.02f, 0.4f, true, 0.012 },    // Robot: one note, whatever is sung
    { { 0, 2, 4, -7 }, { 0.5f, 0.45f, 0.45f, 0.4f }, 0.05f, 0.0f, false, 0.012 }, // Chord Machine
    { { 0, 0, 0, 0 }, { 0.0f, 0.0f, 0.0f, 0.0f }, 0.80f, 0.0f, false, 0.012 },   // Whisper
    { { 0, 0, 0, 0 }, { 0.8f, 0.0f, 0.0f, 0.0f }, 0.02f, 1.0f, false, 0.055 },   // Talk Box: one gliding pulse wave
} };
constexpr double kRobotNote = 45.0;
double saw(double t, double dt) noexcept { // rounded at the jump (two-sample polynomial)
    double v = 2.0 * t - 1.0;
    if (t < dt) { const double u = t / dt; v -= u + u - u * u - 1.0; }
    else if (t > 1.0 - dt) { const double u = (t - 1.0) / dt; v -= u * u + u + u + 1.0; }
    return v;
}
} // namespace

void TalkingSynth::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    for (auto* s : { &active_, &mix_, &tone_, &noise_, &pulse_ }) s->prepare(sr_, 0.030);
    for (auto& g : oscGain_) g.prepare(sr_, 0.030);
    for (int b = 0; b < kBands; ++b) {
        const auto k = static_cast<size_t>(b);
        g_[k] = std::tan(kPi * std::min(0.45 * sr_, 100.0 * std::pow(95.0, static_cast<double>(b) / (kBands - 1))) / sr_);
        norm_[k] = 1.0 / (1.0 + g_[k] * (g_[k] + 1.0 / 3.2));
    }
    clear();
}

void TalkingSynth::clear() noexcept {
    z_ = {}; voiceLevel_ = {}; carrierLevel_ = {};
    seed_ = 1;
    for (size_t o = 0; o < phase_.size(); ++o) phase_[o] = 0.27 * static_cast<double>(o);
    note_.fill(57.0);
}

void TalkingSynth::reset(bool on) noexcept {
    active_.setImmediate(on ? 1.0f : 0.0f);
    running_ = false; snap_ = true;
}

void TalkingSynth::process(float* const* ch, int nch, int n, bool on, const PitchTracker::Reading& sung, const Settings& s) noexcept {
    const auto& c = kCarriers[static_cast<size_t>(s.type)];
    active_.setTarget(on ? 1.0f : 0.0f);
    mix_.setTarget(static_cast<float>(s.mix)); tone_.setTarget(static_cast<float>(s.tone)); pulse_.setTarget(c.pulse);
    for (size_t o = 0; o < oscGain_.size(); ++o) oscGain_[o].setTarget(c.gain[o]);
    noise_.setTarget(sung.voiced() ? c.noise : std::max(0.6f, c.noise)); // consonants need noise to stay clear
    if (snap_) { for (auto* p : { &mix_, &tone_, &pulse_, &noise_ }) p->setImmediate(p->target()); for (auto& g : oscGain_) g.setImmediate(g.target()); snap_ = false; }
    if (!on && !active_.isSmoothing()) { running_ = false; return; }

    std::array<double, kOscillators> to{}, step{};
    for (size_t o = 0; o < to.size(); ++o) {
        static constexpr double kDetune[kOscillators] = { -0.05, 0.05, 0.0, 0.0 };
        const double base = c.fixed ? kRobotNote : sung.target + scaleInterval(sung.target, c.steps[o], s.key, s.scale);
        to[o] = base + s.pitch + (s.type == static_cast<int>(RobotType::TalkingSynth) ? kDetune[o] : 0.0);
    }
    if (!running_) { clear(); note_ = to; running_ = true; }
    const double move = 1.0 - std::exp(-n / (c.glide * sr_));
    for (size_t o = 0; o < to.size(); ++o) {
        note_[o] += move * (to[o] - note_[o]);
        step[o] = std::min(0.45, 440.0 * std::exp2((note_[o] - 69.0) / 12.0) / sr_);
    }
    const double tilt = (static_cast<double>(tone_.skip(n)) - 0.5) * 24.0; // dB between the lowest and the highest band
    for (int b = 0; b < kBands; ++b) weight_[static_cast<size_t>(b)] = dbToGain(tilt * (static_cast<double>(b) / (kBands - 1) - 0.45));
    const double up = rate(0.003, sr_), down = rate(0.006 * std::pow(40.0, s.smear), sr_), average = rate(0.040, sr_);
    constexpr double kDamp = 1.0 / 3.2;
    for (int i = 0; i < n; ++i) {
        const double x = nch > 1 ? 0.5 * (static_cast<double>(ch[0][i]) + static_cast<double>(ch[1][i])) : static_cast<double>(ch[0][i]);
        const double pulse = static_cast<double>(pulse_.next());
        double carrier = 0.0;
        for (size_t o = 0; o < phase_.size(); ++o) {
            const double g = static_cast<double>(oscGain_[o].next());
            phase_[o] += step[o]; if (phase_[o] >= 1.0) phase_[o] -= 1.0;
            if (g <= 0.0) continue;
            const double other = phase_[o] < 0.7 ? phase_[o] + 0.3 : phase_[o] - 0.7;
            carrier += g * (saw(phase_[o], step[o]) - pulse * saw(other, step[o]));
        }
        seed_ = seed_ * 1664525u + 1013904223u;
        carrier += static_cast<double>(noise_.next()) * (static_cast<double>(seed_ >> 8) / 8388608.0 - 1.0);
        double out = 0.0;
        const double in[2] = { x, carrier };
        std::array<Bands, 2> y;
        for (size_t k = 0; k < 2; ++k) {
            auto& z = z_[k];
            for (size_t b = 0; b < kBands; ++b) { // two equal band-passes in a row
                const double v1 = norm_[b] * (z[0][b] + g_[b] * (in[k] - z[1][b])), v2 = z[1][b] + g_[b] * v1;
                z[0][b] = 2.0 * v1 - z[0][b]; z[1][b] = 2.0 * v2 - z[1][b];
                const double w1 = norm_[b] * (z[2][b] + g_[b] * (kDamp * v1 - z[3][b])), w2 = z[3][b] + g_[b] * w1;
                z[2][b] = 2.0 * w1 - z[2][b]; z[3][b] = 2.0 * w2 - z[3][b];
                y[k][b] = kDamp * w1;
            }
        }
        for (size_t b = 0; b < kBands; ++b) {
            const double a = std::fabs(y[0][b]), k = std::fabs(y[1][b]);
            voiceLevel_[b] += (a > voiceLevel_[b] ? up : down) * (a - voiceLevel_[b]);
            carrierLevel_[b] += average * (k - carrierLevel_[b]);
            out += weight_[b] * y[1][b] * voiceLevel_[b] / (carrierLevel_[b] + 0.004); // the carrier takes over the level of each band
        }
        const double act = smooth(static_cast<double>(active_.next())), mix = static_cast<double>(mix_.next());
        const double dry = 1.0 + act * (dryGain(mix) - 1.0), wet = act * wetGain(mix) * 0.72;
        for (int k = 0; k < nch; ++k) ch[k][i] = static_cast<float>(dry * static_cast<double>(ch[k][i]) + wet * out);
    }
}

// --- Doubler --------------------------------------------------------------------
namespace {
struct Take { double ms, side, rate1, rate2; }; // side -1 = left
struct DoubleModel { std::array<Take, 4> takes; int count; double gain; };
constexpr std::array<DoubleModel, 4> kDoubles = { {
    { { { { 13.0, -0.6, 0.31, 0.83 }, { 19.0, 0.6, 0.37, 0.71 }, {}, {} } }, 2, 0.75 },
    { { { { 21.0, -1.0, 0.23, 0.67 }, { 29.0, 1.0, 0.29, 0.59 }, {}, {} } }, 2, 0.80 },
    { { { { 15.0, -1.0, 0.31, 0.83 }, { 22.0, 1.0, 0.37, 0.71 }, { 28.0, -0.45, 0.23, 0.59 }, { 34.0, 0.45, 0.27, 0.65 } } }, 4, 0.60 },
    { { { { 95.0, 0.0, 0.31, 0.83 }, {}, {}, {} } }, 1, 0.85 },
} };
} // namespace

void Doubler::prepare(double sampleRate) {
    sr_ = sampleRate;
    active_.prepare(sr_, 0.030);
    for (auto* s : { &loose_, &width_, &level_ }) s->prepare(sr_, 0.050);
    for (auto& l : lines_) l.prepare(static_cast<int>(0.115 * sr_));
    lowA_ = 1.0 - std::exp(-kTwoPi * 160.0 / sr_);
}

void Doubler::reset(bool on, int type) noexcept {
    active_.setImmediate(on ? 1.0f : 0.0f);
    type_ = type; time_ = 0.0; warmUp_ = 0; low_ = {};
    for (auto& l : lines_) l.clear();
    snap_ = true;
}

void Doubler::process(float* const* ch, int nch, int n, bool on, int type, double loose, double width, double level) noexcept {
    active_.setTarget(on && type == type_ ? 1.0f : 0.0f);
    if (type != type_ && !active_.isSmoothing()) { type_ = type; active_.setTarget(on ? 1.0f : 0.0f); }
    loose_.setTarget(static_cast<float>(loose)); width_.setTarget(static_cast<float>(width)); level_.setTarget(static_cast<float>(level));
    if (snap_) { for (auto* s : { &loose_, &width_, &level_ }) s->setImmediate(s->target()); snap_ = false; }
    const auto& m = kDoubles[static_cast<size_t>(type_)];
    const bool idle = active_.current() <= 0.0f && !active_.isSmoothing();
    for (int i = 0; i < n; ++i) {
        for (int c = 0; c < nch; ++c) { // the copies leave the low end to the lead
            auto& z = low_[static_cast<size_t>(c)];
            z += lowA_ * (static_cast<double>(ch[c][i]) - z);
            lines_[static_cast<size_t>(c)].push(static_cast<float>(static_cast<double>(ch[c][i]) - z));
        }
        time_ += 1.0 / sr_;
        if (idle) continue;
        const double act = smooth(static_cast<double>(active_.next())), drift = 0.3 + 3.2 * static_cast<double>(loose_.next());
        const double w = static_cast<double>(width_.next()), g = act * m.gain * static_cast<double>(level_.next());
        double add[2] = {};
        for (int t = 0; t < m.count; ++t) {
            const auto& take = m.takes[static_cast<size_t>(t)];
            const double wander = 0.6 * std::sin(kTwoPi * std::fmod(take.rate1 * time_ + 0.21 * t, 1.0)) + 0.4 * std::sin(kTwoPi * std::fmod(take.rate2 * time_ + 0.57 * t, 1.0));
            const double delay = (take.ms + drift * wander) * 0.001 * sr_, side = take.side * w;
            const double left = static_cast<double>(lines_[0].read(delay)), right = nch > 1 ? static_cast<double>(lines_[1].read(delay)) : left;
            const double mid = 0.5 * (left + right);
            add[0] += mid * (1.0 - side); add[1] += mid * (1.0 + side);
        }
        if (nch > 1) for (int c = 0; c < 2; ++c) ch[c][i] += static_cast<float>(g * add[c]);
        else ch[0][i] += static_cast<float>(g * 0.5 * (add[0] + add[1]));
    }
}

// --- Small speaker ----------------------------------------------------------------
namespace {
struct SpeakerModel { double low, high, peakHz, peakQ, peakDb, drive, knee, gain; };
constexpr std::array<SpeakerModel, 5> kSpeakers = { {
    { 320, 3300, 1100, 0.8, 4.0, 2.0, 0.55, 1.15 },   // Telephone
    { 220, 4800, 1900, 1.1, 5.0, 2.5, 0.50, 0.95 },   // Old Radio
    { 480, 4200, 1500, 1.8, 11.0, 5.0, 0.35, 0.80 },  // Megaphone
    { 420, 2700, 1700, 1.5, 7.0, 8.0, 0.25, 0.80 },   // Walkie-Talkie
    { 90, 7500, 180, 0.7, 2.5, 1.6, 0.70, 0.90 },     // Worn Cassette
} };
} // namespace

void SmallSpeaker::prepare(double sampleRate) {
    sr_ = sampleRate;
    for (auto* s : { &active_, &mix_, &dirt_ }) s->prepare(sr_, 0.030);
    size_.prepare(sr_, 0.060);
    crush_.prepare(sr_);
}

void SmallSpeaker::tune(double size) noexcept {
    const auto& m = kSpeakers[static_cast<size_t>(type_)];
    const double scale = std::exp2(1.2 * (0.5 - size)); // a larger box plays lower
    const std::array<BiquadCoeffs, 5> c = {
        designBiquad(FilterType::LowCut, m.low * scale, 0.8, 0.0, sr_), designBiquad(FilterType::Bell, m.peakHz * scale, m.peakQ, m.peakDb, sr_),
        designBiquad(FilterType::HighCut, m.high * scale, 0.54, 0.0, sr_), designBiquad(FilterType::HighCut, m.high * scale, 1.31, 0.0, sr_),
        designBiquad(FilterType::LowCut, m.low * scale, 0.7, 0.0, sr_) };
    for (auto& side : filters_) for (size_t k = 0; k < c.size(); ++k) side[k].setCoeffs(c[k]);
}

void SmallSpeaker::reset(bool on, int type) noexcept {
    active_.setImmediate(on ? 1.0f : 0.0f);
    type_ = type;
    for (auto& side : filters_) for (auto& f : side) f.reset();
    for (auto& c : clip_) c.reset();
    crush_.reset(false);
    snap_ = true;
}

void SmallSpeaker::process(float* const* ch, int nch, int n, bool on, int type, double size, double dirt, double crush, double mix) noexcept {
    active_.setTarget(on && type == type_ ? 1.0f : 0.0f);
    bool retune = size_.isSmoothing();
    if (type != type_ && !active_.isSmoothing()) {
        type_ = type; retune = true;
        for (auto& side : filters_) for (auto& f : side) f.reset();
        active_.setTarget(on ? 1.0f : 0.0f);
    }
    mix_.setTarget(static_cast<float>(mix)); size_.setTarget(static_cast<float>(size)); dirt_.setTarget(static_cast<float>(dirt));
    if (snap_) { for (auto* s : { &mix_, &size_, &dirt_ }) s->setImmediate(s->target()); snap_ = false; retune = true; }
    const double now = static_cast<double>(size_.skip(n));
    if (retune || size_.isSmoothing()) tune(now);
    if (active_.current() <= 0.0f && !active_.isSmoothing()) return;

    const auto& m = kSpeakers[static_cast<size_t>(type_)];
    std::array<std::array<float, kBlock>, 2> wet;
    float* const w[2] = { wet[0].data(), wet[1].data() };
    for (int i = 0; i < n; ++i) {
        const double push = m.drive * std::exp2(5.0 * (static_cast<double>(dirt_.next()) - 0.4)), back = 0.15 / AntialiasedClipper::shape(0.15 * push, m.knee, m.knee); // equally loud for a voice of normal level
        for (int c = 0; c < nch; ++c) {
            auto& f = filters_[static_cast<size_t>(c)];
            const double v = static_cast<double>(f[1].process(f[0].process(ch[c][i])));
            const double y = m.gain * back * clip_[static_cast<size_t>(c)].process(push * v, m.knee, 0.8 * m.knee);
            w[c][i] = f[4].process(f[3].process(f[2].process(static_cast<float>(y))));
        }
    }
    crush_.process(w, nch, n, crush > 0.001, 14.0 - 9.0 * crush, 20000.0 * std::exp2(-2.8 * crush), std::min(1.0, 5.0 * crush));
    for (int i = 0; i < n; ++i) {
        const double act = smooth(static_cast<double>(active_.next())), blend = static_cast<double>(mix_.next());
        const double dry = 1.0 + act * (dryGain(blend) - 1.0), g = act * wetGain(blend);
        for (int c = 0; c < nch; ++c) ch[c][i] = static_cast<float>(dry * static_cast<double>(ch[c][i]) + g * static_cast<double>(w[c][i]));
    }
}

// --- Ducker -----------------------------------------------------------------------
void Ducker::prepare(double sampleRate) noexcept {
    up_ = rate(0.004, sampleRate); down_ = rate(0.060, sampleRate); forget_ = rate(6.0, sampleRate);
    attack_ = rate(0.020, sampleRate); release_ = rate(0.220, sampleRate);
}

void Ducker::reset() noexcept { level_ = loud_ = presence_ = 0.0; }

void Ducker::listen(const double* key, float* presence, int n) noexcept {
    for (int i = 0; i < n; ++i) {
        const double x = std::fabs(key[i]);
        level_ += (x > level_ ? up_ : down_) * (x - level_);
        loud_ += (level_ > loud_ ? down_ : forget_) * (level_ - loud_);
        const double want = std::clamp((level_ / (loud_ + 1e-4) - 0.08) / 0.30, 0.0, 1.0);
        presence_ += (want > presence_ ? attack_ : release_) * (want - presence_);
        presence[i] = static_cast<float>(presence_);
    }
}

} // namespace nightrig::vocalfx
