#include "nightrig/acousticfx/EnsembleFx.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::acousticfx {

static double rate(double seconds, double fs) noexcept { return 1.0 - std::exp(-1.0 / (seconds * fs)); }
static double lowpass(double hz, double fs) noexcept { return 1.0 - std::exp(-kTwoPi * std::min(hz, 0.45 * fs) / fs); }
static double cents(double c) noexcept { return std::exp2(c / 1200.0); }

// --- Pitch ----------------------------------------------------------------------
static constexpr double kNearest = 0.002, kShortLag = 0.014, kLongLag = 0.030, kSplice = 0.006, kWindow = 0.016;

void PitchLine::prepare(double sampleRate) {
    sr_ = sampleRate;
    factor_ = std::max(1, static_cast<int>(sampleRate / 6000.0));
    full_.prepare(static_cast<int>(0.1 * sampleRate));
    int size = 8; while (size < static_cast<int>(0.12 * sampleRate / factor_)) size *= 2;
    coarse_.assign(static_cast<size_t>(size), 0.0f);
    mask_ = size - 1;
    clear();
}

void PitchLine::clear() noexcept { full_.clear(); std::fill(coarse_.begin(), coarse_.end(), 0.0f); sum_ = 0.0; count_ = pos_ = 0; }

void PitchLine::push(double x) noexcept {
    full_.push(static_cast<float>(x));
    sum_ += x;
    if (++count_ == factor_) { pos_ = (pos_ + 1) & mask_; coarse_[static_cast<size_t>(pos_)] = static_cast<float>(sum_ / factor_); sum_ = 0.0; count_ = 0; }
}

double PitchLine::matchingLag(double delay, int direction) const noexcept {
    const double fs = sr_ / factor_;
    const int from = static_cast<int>(kShortLag * fs), to = static_cast<int>(kLongLag * fs), window = static_cast<int>(kWindow * fs);
    const int here = std::max(0, static_cast<int>((delay - count_) / factor_));
    std::array<double, 256> score{};
    int best = from;
    for (int lag = from; lag <= to; ++lag) {
        const int there = here + direction * lag;
        if (there < 0) break;
        double dot = 0.0, power = 1e-9;
        for (int j = 0; j < window; ++j) { const double a = static_cast<double>(coarse(here + j)), b = static_cast<double>(coarse(there + j)); dot += a * b; power += b * b; }
        score[static_cast<size_t>(lag - from)] = dot / std::sqrt(power);
        if (score[static_cast<size_t>(lag - from)] > score[static_cast<size_t>(best - from)]) best = lag;
    }
    double fine = 0.0;
    if (best > from && best < to) { // top of the parabola through three points
        const auto b = static_cast<size_t>(best - from);
        const double l = score[b - 1], m = score[b], r = score[b + 1], bend = l - 2.0 * m + r;
        if (bend < -1e-12) fine = std::clamp(0.5 * (l - r) / bend, -0.5, 0.5);
    }
    return (best + fine) * factor_;
}

void PitchHead::reset(const PitchLine& line, double startSeconds) noexcept { delay_ = old_ = startSeconds * line.sampleRate(); fade_ = 1.0; }

double PitchHead::next(const PitchLine& line, double ratio) noexcept {
    const double fs = line.sampleRate(), move = 1.0 - ratio;
    delay_ += move; old_ += move;
    if (fade_ >= 1.0) {
        const double nearest = kNearest * fs + std::max(0.0, -move) * kSplice * fs, farthest = (kNearest + kLongLag + 0.001) * fs;
        const int direction = delay_ < nearest ? 1 : delay_ > farthest ? -1 : 0;
        if (direction != 0) { old_ = delay_; delay_ += direction * line.matchingLag(delay_, direction); fade_ = 0.0; }
    }
    if (fade_ >= 1.0) return line.read(delay_);
    fade_ = std::min(1.0, fade_ + 1.0 / (kSplice * fs));
    const double t = fade_ * fade_ * (3.0 - 2.0 * fade_);
    return line.read(old_) + t * (line.read(delay_) - line.read(old_));
}

// --- Polyphonic shifter -------------------------------------------------------------
// Each band is a complex signal z = m e^(j p). Its square has twice the phase, its square root half of it, so
// z^2 / m, z * root(z) / root(m) and root(z) * root(m) keep the size m and move the pitch by 2, 1.5 and 0.5.
void PolyShifter::prepare(double sampleRate) noexcept {
    skip_ = std::max(1, static_cast<int>(sampleRate / 44100.0));
    const double fs = sampleRate / skip_;
    constexpr double kWidth = 0.7;                                  // half width of a band over the distance to the next
    const double turn = 4.0 * std::atan(0.5 / kWidth);              // phase between neighbours where they meet
    bands_ = 0;
    for (double hz = 55.0; hz < 6200.0 && bands_ < kBands; ++bands_) {
        const double gap = std::max(20.0, 0.09 * hz);
        const auto k = static_cast<size_t>(bands_);
        const double pole = std::exp(-kTwoPi * kWidth * gap / fs), w = kTwoPi * hz / fs;
        coeff_[k] = static_cast<float>(1.0 - pole);
        turnRe_[k] = static_cast<float>(pole * std::cos(w)); turnIm_[k] = static_cast<float>(pole * std::sin(w));
        constexpr double kRatio[4] = { 0.5, 1.0, 1.5, 2.0 }, kLevel[4] = { 1.28, 1.40, 1.50, 1.62 };
        for (size_t s = 0; s < 4; ++s) {
            const double angle = -kRatio[s] * turn * std::fmod(static_cast<double>(k), 4096.0);
            postRe_[s][k] = static_cast<float>(kLevel[s] * std::cos(angle)); postIm_[s][k] = static_cast<float>(kLevel[s] * std::sin(angle));
        }
        hz += gap;
    }
    signRate_ = static_cast<float>(rate(0.004, fs));
    clear();
}

void PolyShifter::clear() noexcept {
    for (auto* b : { &re1_, &im1_, &re2_, &im2_, &size_, &rootRe_, &rootIm_ }) b->fill(0.0f);
    sign_.fill(1.0f); wantSign_.fill(1.0f);
    hold_ = {}; sum_ = 0.0; phase_ = sinceAlign_ = 0;
}

/** A square root has two signs. A band follows its louder neighbour, or the two would cancel where they meet. */
void PolyShifter::align() noexcept {
    const auto dot = [this](size_t a, size_t b) {
        const auto& c = postRe_[0]; const auto& d = postIm_[0];
        const float ar = rootRe_[a] * c[a] - rootIm_[a] * d[a], ai = rootRe_[a] * d[a] + rootIm_[a] * c[a];
        const float br = rootRe_[b] * c[b] - rootIm_[b] * d[b], bi = rootRe_[b] * d[b] + rootIm_[b] * c[b];
        return (ar * br + ai * bi) * wantSign_[a] * wantSign_[b];
    };
    const auto count = static_cast<size_t>(bands_);
    for (size_t k = 1; k < count; ++k) if (size_[k] < 0.8f * size_[k - 1] && dot(k, k - 1) < 0.0f) wantSign_[k] = -wantSign_[k];
    for (size_t k = count - 1; k-- > 0;) if (size_[k] < 0.8f * size_[k + 1] && dot(k, k + 1) < 0.0f) wantSign_[k] = -wantSign_[k];
}

double PolyShifter::run(Step step) noexcept {
    const auto s = static_cast<size_t>(static_cast<int>(step) - 1);
    const auto count = static_cast<size_t>(bands_);
    const auto& c = postRe_[s]; const auto& d = postIm_[s];
    constexpr float kTiny = 1e-12f;
    float sum = 0.0f;
    switch (step) {
        case Step::Down: for (size_t k = 0; k < count; ++k) sum += sign_[k] * std::sqrt(size_[k]) * (rootRe_[k] * c[k] - rootIm_[k] * d[k]); break;
        case Step::Unison: for (size_t k = 0; k < count; ++k) sum += re2_[k] * c[k] - im2_[k] * d[k]; break;
        case Step::Fifth: for (size_t k = 0; k < count; ++k) {
            const float re = re2_[k] * rootRe_[k] - im2_[k] * rootIm_[k], im = re2_[k] * rootIm_[k] + im2_[k] * rootRe_[k];
            sum += sign_[k] * (re * c[k] - im * d[k]) / std::sqrt(size_[k] + kTiny);
        } break;
        case Step::Up: for (size_t k = 0; k < count; ++k) sum += ((re2_[k] * re2_[k] - im2_[k] * im2_[k]) * c[k] - 2.0f * re2_[k] * im2_[k] * d[k]) / (size_[k] + kTiny); break;
        case Step::None: break;
    }
    return static_cast<double>(sum);
}

void PolyShifter::next(double x, Step a, Step b, double& outA, double& outB) noexcept {
    sum_ += x;
    if (++phase_ >= skip_) {
        const auto in = static_cast<float>(sum_ / skip_);
        phase_ = 0; sum_ = 0.0;
        const auto count = static_cast<size_t>(bands_);
        for (size_t k = 0; k < count; ++k) {
            const float r1 = turnRe_[k] * re1_[k] - turnIm_[k] * im1_[k] + coeff_[k] * in, i1 = turnRe_[k] * im1_[k] + turnIm_[k] * re1_[k];
            const float r2 = turnRe_[k] * re2_[k] - turnIm_[k] * im2_[k] + coeff_[k] * r1, i2 = turnRe_[k] * im2_[k] + turnIm_[k] * re2_[k] + coeff_[k] * i1;
            re1_[k] = r1; im1_[k] = i1; re2_[k] = r2; im2_[k] = i2;
            size_[k] = std::sqrt(r2 * r2 + i2 * i2);
        }
        const auto rooted = [](Step s) { return s == Step::Down || s == Step::Fifth; };
        if (rooted(a) || rooted(b)) {
            for (size_t k = 0; k < count; ++k) {
                const float re = std::sqrt(std::max(0.0f, 0.5f * (size_[k] + re2_[k]))), im = std::copysign(std::sqrt(std::max(0.0f, 0.5f * (size_[k] - re2_[k]))), im2_[k]);
                const float same = re * rootRe_[k] + im * rootIm_[k] < 0.0f ? -1.0f : 1.0f; // go on turning the same way
                rootRe_[k] = same * re; rootIm_[k] = same * im;
                sign_[k] += signRate_ * (wantSign_[k] - sign_[k]);
            }
            if (++sinceAlign_ >= 32) { sinceAlign_ = 0; align(); }
        }
        hold_[0] = { hold_[0][1], run(a) };
        hold_[1] = { hold_[1][1], run(b) };
    }
    const double t = static_cast<double>(phase_ + 1) / skip_;
    outA = skip_ == 1 ? hold_[0][1] : hold_[0][0] + t * (hold_[0][1] - hold_[0][0]);
    outB = skip_ == 1 ? hold_[1][1] : hold_[1][0] + t * (hold_[1][1] - hold_[1][0]);
}

// --- Harmony ----------------------------------------------------------------------
struct HarmonyData { PolyShifter::Step step[2]; double gain[2]; };
static constexpr HarmonyData kHarmonies[static_cast<size_t>(HarmonyType::kCount)] = {
    { { PolyShifter::Step::Down, PolyShifter::Step::None }, { 1.0, 0.0 } }, { { PolyShifter::Step::Up, PolyShifter::Step::None }, { 1.0, 0.0 } },
    { { PolyShifter::Step::Down, PolyShifter::Step::Up }, { 0.8, 0.6 } },   { { PolyShifter::Step::Up, PolyShifter::Step::Unison }, { 0.6, 0.8 } },
    { { PolyShifter::Step::Fifth, PolyShifter::Step::None }, { 1.0, 0.0 } }, { { PolyShifter::Step::Fifth, PolyShifter::Step::Up }, { 0.8, 0.6 } },
};

void Harmony::prepare(double sampleRate) {
    sr_ = sampleRate;
    fade_.prepare(sr_, 0.045);
    for (auto* s : { &detune_, &tone_, &level_, &direct_ }) s->prepare(sr_, 0.030);
    shifter_.prepare(sr_);
    for (auto& l : lines_) l.prepare(sr_);
    for (int k = 0; k < 2; ++k) guard_[static_cast<size_t>(k)].setCoeffs(designBiquad(FilterType::HighCut, 9000.0, butterworthQ(2, k), 0.0, sr_));
}

void Harmony::clear() noexcept {
    shifter_.clear();
    for (auto& b : guard_) b.reset();
    for (size_t v = 0; v < 2; ++v) { lines_[v].clear(); heads_[v].reset(lines_[v], 0.004); }
    low_ = {};
}

void Harmony::reset(bool on, int type) noexcept { fade_.reset(on, type); clear(); snap_ = true; }

void Harmony::process(float* const* ch, int nch, int n, bool on, int type, const Settings& s) noexcept {
    detune_.setTarget(static_cast<float>(s.detune)); tone_.setTarget(static_cast<float>(s.tone));
    level_.setTarget(static_cast<float>(2.0 * s.level)); direct_.setTarget(static_cast<float>(s.direct * s.direct));
    if (snap_) { for (auto* p : { &detune_, &tone_, &level_, &direct_ }) p->setImmediate(p->target()); snap_ = false; }
    const double spread = 20.0 * detune_.skip(n), toneA = lowpass(900.0 * std::pow(18.0, tone_.skip(n)), sr_);
    bool fresh = false;
    if (!fade_.update(on, type, n, fresh)) { level_.skip(n); direct_.skip(n); return; }
    if (fresh) clear();
    const auto& h = kHarmonies[fade_.type()];
    const double ratio[2] = { cents(0.5 * spread), cents(-0.5 * spread) };
    for (int i = 0; i < n; ++i) {
        const float in = nch > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
        double raw[2];
        shifter_.next(static_cast<double>(guard_[1].process(guard_[0].process(in))), h.step[0], h.step[1], raw[0], raw[1]);
        for (size_t v = 0; v < 2; ++v) {
            if (h.step[v] == PolyShifter::Step::None) continue;
            lines_[v].push(raw[v]);
            low_[v] += toneA * (h.gain[v] * heads_[v].next(lines_[v], ratio[v]) - low_[v]);
        }
        const double active = fade_.next(), wet = active * level_.next(), dry = 1.0 + active * (direct_.next() - 1.0);
        if (nch > 1) { // two copies sit a little apart
            const double own = h.gain[1] > 0.0 ? 1.2 : 1.0, other = 2.0 - own;
            ch[0][i] = static_cast<float>(ch[0][i] * dry + wet * (own * low_[0] + other * low_[1]));
            ch[1][i] = static_cast<float>(ch[1][i] * dry + wet * (other * low_[0] + own * low_[1]));
        } else ch[0][i] = static_cast<float>(ch[0][i] * dry + wet * (low_[0] + low_[1]));
    }
}

// --- Sympathetic strings ------------------------------------------------------------
struct TuningData { int count; double notes[SympatheticStrings::kStrings]; }; // semitones above the key in octave 3
static constexpr TuningData kTunings[static_cast<size_t>(StringTuning::kCount)] = {
    { 6, { -12, 0, 0.06, 12, 12.05, 24 } },
    { 9, { -12, -5, 0, 7, 12, 19, 24, 31, 36 } },
    { 11, { -12, -5, 0, 4, 7, 12, 16, 19, 24, 28, 31 } },
    { 11, { -12, -5, 0, 3, 7, 12, 15, 19, 24, 27, 31 } },
    { 13, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 } },
};

void SympatheticStrings::prepare(double sampleRate) {
    sr_ = sampleRate;
    fade_.prepare(sr_, 0.0);
    for (auto* s : { &logDecay_, &tone_, &level_ }) s->prepare(sr_, 0.050);
    for (auto& s : strings_) s.line.prepare(static_cast<int>(sr_ / 60.0));
    high_ = lowpass(140.0, sr_);
}

void SympatheticStrings::clear() noexcept {
    const auto& t = kTunings[fade_.type() / 12];
    const int key = fade_.type() % 12;
    for (int k = 0; k < kStrings; ++k) {
        auto& s = strings_[static_cast<size_t>(k)];
        s.hz = k < t.count ? 440.0 * std::exp2((48.0 + key + t.notes[k] - 69.0) / 12.0) : 0.0;
        s.line.clear(); s.low = s.rest = 0.0;
    }
    input_ = wet_ = reference_ = 0.0;
}

void SympatheticStrings::reset(bool on, int tuning, int key) noexcept { fade_.reset(on, 12 * tuning + key); clear(); snap_ = true; }

void SympatheticStrings::process(float* const* ch, int nch, int n, bool on, int tuning, int key, double decay, double tone, double level) noexcept {
    logDecay_.setTarget(static_cast<float>(std::log(decay))); tone_.setTarget(static_cast<float>(tone)); level_.setTarget(static_cast<float>(1.6 * level));
    if (snap_) { for (auto* p : { &logDecay_, &tone_, &level_ }) p->setImmediate(p->target()); snap_ = false; }
    const double seconds = std::exp(static_cast<double>(logDecay_.skip(n))), a = lowpass(1500.0 * std::pow(10.0, tone_.skip(n)), sr_);
    bool fresh = false;
    if (!fade_.update(on, 12 * tuning + key, n, fresh)) { level_.skip(n); return; }
    if (fresh) clear();

    struct Loop { double delay, gain, send, rumbleA; } loop[kStrings];
    int count = 0;
    for (; count < kStrings && strings_[static_cast<size_t>(count)].hz > 0.0; ++count) {
        const double hz = strings_[static_cast<size_t>(count)].hz, w = kTwoPi * hz / sr_, b = 1.0 - a;
        // A filter keeps offsets and rumble from circling. The gain makes up for what it takes from the lowest partial,
        // and that must stay well below what the string loses per round (13.8 / (hz * seconds)), or the partials
        // above it would grow. So long, low strings get a lower corner.
        const double rumble = std::min(15.0, 0.4 * std::sqrt(13.8 * hz / seconds));
        const double lag = std::atan2(b * std::sin(w), 1.0 - b * std::cos(w)) / w - std::atan(rumble / hz) / w; // of both filters, in samples
        const double thin = 1.0 / std::sqrt(1.0 + rumble * rumble / (hz * hz)), loss = thin * a / std::sqrt(1.0 - 2.0 * b * std::cos(w) + b * b);
        const double keep = std::pow(10.0, -3.0 / (hz * seconds));
        const double g = std::min(1.0 + std::min(0.02, 1.5 * rumble / hz), keep / loss); // a dark Tone shortens the high strings, as on a real one; the limit keeps rumble from growing
        loop[count] = { sr_ / hz - lag - 1.0, g, std::sqrt(1.0 - std::min(0.9998, g * loss)), lowpass(rumble, sr_) }; // read() before push() adds one sample
    }
    const double envUp = rate(0.005, sr_), envDown = rate(0.2, sr_), forget = std::exp(-1.0 / (6.0 * sr_));
    for (int i = 0; i < n; ++i) {
        const double in = static_cast<double>(nch > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i]), blend = fade_.next();
        input_ += high_ * (in - input_);
        // A string tuned exactly to a held note would grow without end. The louder they ring against the playing,
        // the less they are fed; what already rings dies away undisturbed.
        reference_ = std::max(std::fabs(in), reference_ * forget);
        const double full = wet_ / (0.25 * reference_ + 1e-9), feed = blend * (in - input_) / (1.0 + full * full * full * full);
        double out[2] = {};
        for (int k = 0; k < count; ++k) {
            auto& s = strings_[static_cast<size_t>(k)];
            s.low += a * (static_cast<double>(s.line.read(loop[k].delay)) - s.low);
            s.rest += loop[k].rumbleA * (s.low - s.rest);
            const double y = loop[k].send * feed + loop[k].gain * (s.low - s.rest);
            s.line.push(static_cast<float>(y));
            const double left = k % 2 == 0 ? 1.0 : 0.45;
            out[0] += left * s.low; out[1] += (1.45 - left) * s.low;
        }
        const double size = std::max(std::fabs(out[0]), std::fabs(out[1]));
        wet_ += (size > wet_ ? envUp : envDown) * (size - wet_);
        const double gain = blend * level_.next();
        if (nch > 1) for (int c = 0; c < 2; ++c) ch[c][i] += static_cast<float>(gain * out[c]);
        else ch[0][i] += static_cast<float>(gain * 0.69 * (out[0] + out[1]));
    }
}

// --- Ensemble -------------------------------------------------------------------------
struct Seat { double pan, delayMs, driftHz, swayHz, vibratoHz, toneHz; };
static constexpr Seat kSeats[Ensemble::kVoices] = { // the first two are also the "Double"
    { -0.8, 13.0, 0.31, 0.83, 5.3, 7000 }, { 0.8, 21.0, 0.37, 0.71, 5.7, 6200 }, { -0.35, 27.0, 0.23, 0.97, 5.1, 5200 }, { 0.4, 17.0, 0.43, 0.67, 6.1, 8000 },
    { -1.0, 32.0, 0.29, 0.79, 5.5, 4800 }, { 1.0, 29.0, 0.41, 0.89, 4.9, 5600 }, { -0.6, 23.0, 0.19, 1.03, 5.9, 6600 }, { 0.6, 35.0, 0.35, 0.61, 5.2, 4500 },
};

void Ensemble::prepare(double sampleRate) {
    sr_ = sampleRate;
    fade_.prepare(sr_, 0.060);
    for (auto* s : { &detune_, &width_, &mix_ }) s->prepare(sr_, 0.050);
    for (auto& v : voices_) v.gain.prepare(sr_, 0.080);
    line_.prepare(sr_);
}

void Ensemble::clear() noexcept {
    line_.clear();
    reeds_[0].reset(line_, 0.010); reeds_[1].reset(line_, 0.022);
    for (size_t v = 0; v < voices_.size(); ++v) { auto& s = voices_[v]; s.low = 0.0; s.drift = 0.37 * static_cast<double>(v); s.sway = 0.61 * static_cast<double>(v); s.vibrato = 0.23 * static_cast<double>(v); }
}

void Ensemble::reset(bool on, int type) noexcept { fade_.reset(on, type); clear(); snap_ = true; }

void Ensemble::process(float* const* ch, int nch, int n, bool on, int type, const Settings& s) noexcept {
    detune_.setTarget(static_cast<float>(s.detune)); width_.setTarget(static_cast<float>(s.width)); mix_.setTarget(static_cast<float>(s.mix));
    bool fresh = false;
    const bool run = fade_.update(on, type, n, fresh);
    const auto kind = static_cast<EnsembleType>(fade_.type());
    const int players = kind == EnsembleType::Section ? std::clamp(static_cast<int>(s.players + 0.5), 2, kVoices) : 2;
    for (int v = 0; v < kVoices; ++v) voices_[static_cast<size_t>(v)].gain.setTarget(v < players ? static_cast<float>(1.0 / std::sqrt(players)) : 0.0f);
    const bool jump = snap_ || fresh;
    if (jump) for (auto& v : voices_) v.gain.setImmediate(v.gain.target());
    if (snap_) { for (auto* p : { &detune_, &width_, &mix_ }) p->setImmediate(p->target()); snap_ = false; }
    if (!run) { for (auto* p : { &detune_, &width_, &mix_ }) p->skip(n); return; }
    if (fresh) clear();

    const double detune = detune_.skip(n), width = nch > 1 ? static_cast<double>(width_.skip(n)) : 0.0;
    std::array<double, kVoices> tone{}, leftStep{}, rightStep{};
    for (size_t v = 0; v < voices_.size(); ++v) {
        tone[v] = lowpass(kSeats[v].toneHz, sr_);
        const double angle = 0.25 * kPi * (1.0 + width * kSeats[v].pan);
        const double l = nch > 1 ? 1.4142 * std::cos(angle) : 1.0, r = 1.4142 * std::sin(angle);
        if (jump) { left_[v] = l; right_[v] = r; }
        leftStep[v] = (l - left_[v]) / n; rightStep[v] = (r - right_[v]) / n;
    }
    if (jump) detuneNow_ = detune;
    const double detuneStep = (detune - detuneNow_) / n;
    // Pitch follows the slope of the delay: a sine of f Hz and A samples bends by 2 pi f A / fs.
    const auto depth = [this](double bendCents, double hz) { return (cents(bendCents) - 1.0) * sr_ / (kTwoPi * hz); }; // at full Detune
    std::array<std::array<double, 3>, kVoices> bend;
    for (size_t v = 0; v < voices_.size(); ++v) bend[v] = { depth(14.0, kSeats[v].driftHz), depth(9.0, kSeats[v].swayHz), depth(8.0, kSeats[v].vibratoHz) };
    const double up = cents(25.0 * detune), down = cents(-25.0 * detune);
    for (int i = 0; i < n; ++i) {
        line_.push(static_cast<double>(nch > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i]));
        detuneNow_ += detuneStep;
        for (size_t v = 0; v < voices_.size(); ++v) { left_[v] += leftStep[v]; right_[v] += rightStep[v]; }
        double l = 0.0, r = 0.0;
        if (kind == EnsembleType::Musette) {
            const double a = 0.7071 * reeds_[0].next(line_, up), b = 0.7071 * reeds_[1].next(line_, down);
            l = left_[0] * a + left_[1] * b; r = right_[0] * a + right_[1] * b;
        } else {
            for (size_t v = 0; v < voices_.size(); ++v) {
                auto& p = voices_[v];
                const auto& seat = kSeats[v];
                const auto turn = [this](double& phase, double hz) { phase += hz / sr_; if (phase >= 1.0) phase -= 1.0; return std::sin(kTwoPi * phase); };
                const double drift = turn(p.drift, seat.driftHz), sway = turn(p.sway, seat.swayHz), vibrato = turn(p.vibrato, seat.vibratoHz);
                const double gain = p.gain.next();
                if (gain <= 0.0) continue;
                const double move = detuneNow_ * (drift * bend[v][0] + sway * bend[v][1] + vibrato * bend[v][2]);
                p.low += tone[v] * (line_.read(seat.delayMs * 0.001 * sr_ + move) - p.low);
                const double y = gain * (1.0 + 0.12 * sway) * p.low;
                l += left_[v] * y; r += right_[v] * y;
            }
        }
        const double mix = fade_.next() * mix_.next();
        const double dry = std::cos(0.5 * kPi * mix), wet = std::sin(0.5 * kPi * mix);
        ch[0][i] = static_cast<float>(dry * ch[0][i] + wet * l);
        if (nch > 1) ch[1][i] = static_cast<float>(dry * ch[1][i] + wet * r);
    }
}

} // namespace nightrig::acousticfx
