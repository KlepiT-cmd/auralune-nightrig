#include "nightrig/pedals/SpacePedals.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::pedals {

static double rate(double seconds, double fs) noexcept { return 1.0 - std::exp(-1.0 / (seconds * fs)); }
static double lowpass(double hz, double fs) noexcept { return 1.0 - std::exp(-kTwoPi * std::min(hz, 0.45 * fs) / fs); }
/** Mix law that keeps the direct sound at full level up to the middle. */
static float dryGain(double mix) noexcept { return static_cast<float>(std::min(1.0, 2.0 - 2.0 * mix)); }
static float wetGain(double mix) noexcept { return static_cast<float>(std::min(1.0, 2.0 * mix)); }

// --- DelayLine --------------------------------------------------------------
void DelayLine::prepare(int maxDelay) {
    int size = 8;
    while (size < maxDelay + 4) size *= 2;
    data_.assign(static_cast<size_t>(size), 0.0f);
    mask_ = size - 1;
    pos_ = 0;
    cleared_ = size; // assign() left it silent
}

void DelayLine::clear() noexcept { std::fill(data_.begin() + cleared_, data_.end(), 0.0f); cleared_ = mask_ + 1; }

bool DelayLine::clearSome(int count) noexcept {
    const int size = mask_ + 1, end = std::min(size, cleared_ + count);
    std::fill(data_.begin() + cleared_, data_.begin() + end, 0.0f);
    cleared_ = end;
    return cleared_ == size;
}

float DelayLine::read(double delay) const noexcept {
    const int i = static_cast<int>(delay);
    const float f = static_cast<float>(delay - i);
    const float a = at(i - 1), b = at(i), c = at(i + 1), d = at(i + 2);
    const float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.0f * c - 0.5f * d, c3 = 0.5f * (d - a) + 1.5f * (b - c);
    return ((c3 * f + c2) * f + c1) * f + b;
}

// --- Modulation -------------------------------------------------------------
void Modulation::prepare(double sampleRate) {
    sr_ = sampleRate;
    for (auto& l : lines_) l.prepare(static_cast<int>(0.040 * sr_));
    active_.prepare(sr_, 0.015);
    depth_.prepare(sr_, 0.050);
    mix_.prepare(sr_, 0.030);
}

void Modulation::clear() noexcept {
    for (auto& l : lines_) l.clear();
    ap_ = {}; feedback_ = {};
    phase_ = 0.0;
}

void Modulation::reset(bool on, int type) noexcept {
    clear();
    type_ = type;
    active_.setImmediate(on ? 1.0f : 0.0f);
    warmUp_ = 0;
    snap_ = true;
}

void Modulation::process(float* const* ch, int nch, int n, bool on, int type, double rateHz, double depth, double mix) noexcept {
    depth_.setTarget(static_cast<float>(depth));
    mix_.setTarget(static_cast<float>(mix));
    if (snap_) { depth_.setImmediate(depth_.target()); mix_.setImmediate(mix_.target()); snap_ = false; }
    if (!active_.isSmoothing() && active_.current() <= 0.0f) {
        if (!on) { warmUp_ = 0; return; }
        if (warmUp_ <= 0 || type != type_) {
            clear();
            type_ = type;
            warmUp_ = static_cast<int>(0.022 * sr_); // the delay line fills up first
        }
    }
    warmUp_ = std::max(0, warmUp_ - n);
    active_.setTarget(on && type == type_ && warmUp_ <= 0 ? 1.0f : 0.0f);
    const auto kind = static_cast<ModType>(type_);
    const double step = rateHz / sr_;
    for (int i = 0; i < n; ++i) {
        const double d = depth_.next(), m = mix_.next(), act = active_.next();
        for (int c = 0; c < nch; ++c) {
            auto& line = lines_[static_cast<size_t>(c)];
            const double x = ch[c][i];
            double y = x;
            // Quarter-cycle offset between the sides: wide, and still fine in mono.
            // The stereo tremolo swings from side to side; tremolo and scanner move both sides together.
            const double offset = kind == ModType::Tremolo || kind == ModType::ScannerVibrato ? 0.0 : kind == ModType::StereoTremolo ? 0.5 : 0.25;
            const double lfo = std::sin(kTwoPi * (phase_ + offset * c));
            switch (kind) {
                case ModType::Chorus: {
                    line.push(static_cast<float>(x));
                    const double wet = line.read((0.012 + 0.005 * d * lfo) * sr_);
                    y = (x + m * wet) / std::sqrt(1.0 + m * m);
                    break;
                }
                case ModType::Flanger: {
                    const double t = 0.0007 + 0.0055 * d * (0.5 + 0.5 * lfo) * (0.5 + 0.5 * lfo);
                    line.push(static_cast<float>(x + 0.62 * feedback_[static_cast<size_t>(c)]));
                    const double wet = line.read(std::max(1.0, t * sr_));
                    feedback_[static_cast<size_t>(c)] = wet;
                    y = (x + m * wet) / (1.0 + 0.6 * m);
                    break;
                }
                case ModType::Phaser: {
                    auto& z = ap_[static_cast<size_t>(c)];
                    const double t = std::tan(kPi * std::min(0.4 * sr_, 280.0 * std::pow(9.0, d * (0.5 + 0.5 * lfo))) / sr_);
                    const double a = (t - 1.0) / (t + 1.0);
                    double v = x + 0.45 * feedback_[static_cast<size_t>(c)];
                    for (auto& s : z) { const double o = a * v + s; s = v - a * o; v = o; }
                    feedback_[static_cast<size_t>(c)] = v;
                    y = (x + m * v) / (1.0 + 0.4 * m);
                    break;
                }
                case ModType::ScannerVibrato: { // half mix = chorus-vibrato, full mix = vibrato only
                    line.push(static_cast<float>(x));
                    const double wet = line.read((0.0012 + 0.0009 * d * lfo) * sr_);
                    y = x + m * (wet - x);
                    break;
                }
                case ModType::StereoTremolo:
                case ModType::Tremolo:
                default: y = x * (1.0 - m * d * (0.5 + 0.5 * lfo)); break;
            }
            ch[c][i] = static_cast<float>(x + act * (y - x));
        }
        phase_ += step;
        if (phase_ >= 1.0) phase_ -= 1.0;
    }
}

// --- Delay ------------------------------------------------------------------
void Delay::prepare(double sampleRate) {
    sr_ = sampleRate;
    for (auto& l : lines_) l.prepare(static_cast<int>(kMaxSeconds * sr_) + 8);
    for (auto* s : { &send_, &dry_, &wet_, &feedback_, &cross_, &tone_ }) s->prepare(sr_, 0.030);
    glide_ = rate(0.080, sr_);
    hpA_ = lowpass(110.0, sr_);
}

void Delay::clear() noexcept {
    for (auto& l : lines_) l.clear();
    low_ = {}; high_ = {};
    for (auto& t : tape_) t.reset();
}

void Delay::reset(bool on, double seconds) noexcept {
    clear();
    send_.setImmediate(on ? 1.0f : 0.0f);
    snap_ = true;
    time_ = seconds * sr_;
    tail_ = 0.0;
}

void Delay::process(float* const* ch, int nch, int n, bool on, double seconds, double feedback, double tone, double mix, bool pingPong, const float* gate) noexcept {
    const double target = std::clamp(seconds, 0.001, kMaxSeconds) * sr_;
    send_.setTarget(on ? 1.0f : 0.0f);
    dry_.setTarget(on ? dryGain(mix) : 1.0f);
    wet_.setTarget(wetGain(mix));
    feedback_.setTarget(static_cast<float>(std::min(feedback, 0.95)));
    cross_.setTarget(pingPong && nch > 1 ? 1.0f : 0.0f);
    tone_.setTarget(static_cast<float>(tone));
    const bool jump = snap_;
    if (snap_) { for (auto* s : { &dry_, &wet_, &feedback_, &cross_, &tone_ }) s->setImmediate(s->target()); snap_ = false; }
    // Until the repeats have fallen by 80 dB; a shortened time still glides past the old ones.
    const double ring = std::max(target, time_) * (2.0 + 80.0 / std::max(0.45, -20.0 * std::log10(std::clamp(feedback, 1e-4, 0.95))));
    if (on) {
        if (tail_ <= 0.0) { clear(); time_ = target; } // waking up
        tail_ = ring;
    } else {
        if (tail_ <= 0.0 && !dry_.isSmoothing()) { // idle: wipe the old repeats a little at a time
            for (auto& l : lines_) l.clearSome(64 * n);
            return;
        }
        tail_ = std::min(ring, tail_ + std::max(0.0, ring - ring_) - n); // follow Time and Feedback while ringing
    }
    ring_ = ring;
    for (int c = 0; c < nch; ++c) sanitizeBuffer(ch[c], n); // one bad sample would circulate forever
    const double lpTo = lowpass(900.0 * std::pow(12.0, tone_.skip(n)), sr_);
    if (jump) lpA_ = lpTo;
    const double lpStep = (lpTo - lpA_) / n;
    for (int i = 0; i < n; ++i) {
        time_ += glide_ * (target - time_);
        lpA_ += lpStep;
        const float send = send_.next(), dry = dry_.next(), wet = wet_.next() * (gate != nullptr ? gate[i] : 1.0f), fb = feedback_.next(), cross = cross_.next();
        float out[2] = {};
        for (int c = 0; c < nch; ++c) {
            const auto k = static_cast<size_t>(c);
            const double e = lines_[k].read(std::max(1.0, time_ - 0.5)); // the saturator delays by half a sample
            low_[k] += lpA_ * (e - low_[k]);
            high_[k] += hpA_ * (low_[k] - high_[k]);
            out[c] = static_cast<float>(low_[k] - high_[k]);
        }
        if (nch == 1) out[1] = out[0];
        const float mid = nch > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
        for (int c = 0; c < nch; ++c) {
            const float x = ch[c][i];
            // Ping-pong: the left side gets the input, each side feeds the other.
            const float in = send * (x + cross * ((c == 0 ? mid : 0.0f) - x));
            const float back = fb * (out[c] + cross * (out[1 - c] - out[c]));
            constexpr double kTape = 2.9; // gentle limit of the repeats
            lines_[static_cast<size_t>(c)].push(static_cast<float>(tape_[static_cast<size_t>(c)].process(in + back, kTape, kTape)));
        }
        for (int c = 0; c < nch; ++c) ch[c][i] = dry * ch[c][i] + wet * out[c];
    }
    lpA_ = lpTo;
}

double repeatSeconds(double seconds, double feedback) noexcept {
    return seconds * (1.0 + 60.0 / (-20.0 * std::log10(std::clamp(feedback, 1e-3, 0.95))));
}

// --- Reverb -----------------------------------------------------------------
struct ReverbVoice { double scale, preDelay, diffusion, high, low, gain; };
static const ReverbVoice& voice(int type) noexcept {
    static const std::array<ReverbVoice, static_cast<size_t>(ReverbType::kCount)> v = { {
        { 0.55, 0.000, 0.45, 3800.0, 180.0, 0.28 },  // Spring
        { 0.42, 0.004, 0.60, 6500.0, 110.0, 0.27 },  // Room
        { 0.70, 0.001, 0.70, 11000.0, 140.0, 0.32 }, // Plate
        { 1.35, 0.022, 0.68, 7000.0, 70.0, 0.49 },   // Hall
    } };
    return v[static_cast<size_t>(std::clamp(type, 0, static_cast<int>(ReverbType::kCount) - 1))];
}

void Reverb::prepare(double sampleRate) {
    sr_ = sampleRate;
    pre_.prepare(static_cast<int>(0.030 * sr_) + 8);
    for (auto& d : diffusers_) d.prepare(static_cast<int>(0.030 * sr_) + 8);
    for (auto& l : lines_) l.prepare(static_cast<int>(0.110 * sr_) + 16);
    stretch_ = std::max(1, static_cast<int>(sr_ / 10500.0)); // dispersion acts below about 5 kHz
    springState_.assign(static_cast<size_t>(kSpring * stretch_), 0.0);
    for (auto* s : { &send_, &dry_, &wet_ }) s->prepare(sr_, 0.030);
    active_.prepare(sr_, 0.015);
    logDecay_.prepare(sr_, 0.080);
    tone_.prepare(sr_, 0.050);
    select(type_);
}

void Reverb::select(int type) noexcept {
    static constexpr double kMs[kLines] = { 31.3, 36.7, 40.9, 45.1, 52.3, 58.7, 64.9, 73.1 };
    static constexpr double kDiffMs[kDiffusers] = { 4.77, 3.59, 12.73, 9.31 };
    type_ = type;
    const auto& v = voice(type_);
    for (size_t i = 0; i < length_.size(); ++i) length_[i] = kMs[i] * v.scale * 0.001 * sr_;
    for (size_t i = 0; i < diffLength_.size(); ++i) diffLength_[i] = std::max(2.0, kDiffMs[i] * std::sqrt(v.scale) * 0.001 * sr_);
    preDelay_ = static_cast<int>(v.preDelay * sr_);
    pre_.clear();
    for (auto& d : diffusers_) d.clear();
    for (auto& l : lines_) l.clear();
    std::fill(springState_.begin(), springState_.end(), 0.0);
    damp_ = {};
    springLow_ = springLow2_ = inHigh_ = phase_ = 0.0;
    springPos_ = 0;
    jump_ = true;
}

void Reverb::reset(bool on, int type) noexcept {
    select(type);
    send_.setImmediate(on ? 1.0f : 0.0f);
    snap_ = true;
    active_.setImmediate(1.0f);
    tail_ = 0.0;
}

void Reverb::process(float* const* ch, int nch, int n, bool on, int type, double decay, double tone, double mix, const float* gate) noexcept {
    send_.setTarget(on ? 1.0f : 0.0f);
    dry_.setTarget(on ? dryGain(mix) : 1.0f);
    wet_.setTarget(wetGain(mix));
    logDecay_.setTarget(static_cast<float>(std::log(decay)));
    tone_.setTarget(static_cast<float>(tone));
    if (snap_) { for (auto* s : { &dry_, &wet_, &logDecay_, &tone_ }) s->setImmediate(s->target()); snap_ = false; }
    const double ring = (1.4 * std::max(decay, std::exp(static_cast<double>(logDecay_.current()))) + 0.1) * sr_; // Decay itself is ramped
    if (on) {
        if (tail_ <= 0.0 || (type != type_ && active_.current() <= 0.0f)) {
            if (type != type_) { send_.setImmediate(0.0f); send_.setTarget(1.0f); }
            select(type);
        }
        tail_ = ring;
    } else {
        if (tail_ <= 0.0 && !dry_.isSmoothing()) return;
        tail_ = std::min(ring, tail_ + std::max(0.0, ring - ring_) - n); // follow Decay while ringing
    }
    ring_ = ring;
    for (int c = 0; c < nch; ++c) sanitizeBuffer(ch[c], n); // one bad sample would circulate forever
    active_.setTarget(type == type_ ? 1.0f : 0.0f); // a new type fades the old tail out first

    const auto& v = voice(type_);
    const double seconds = std::exp(logDecay_.skip(n));
    const double dampTo = lowpass(v.high * std::pow(4.0, tone_.skip(n) - 0.6), sr_);
    const double gainTo = v.gain * std::pow(1.8 / seconds, 0.35); // long decays build up more energy
    std::array<double, kLines> lossTo{}, lossStep{}; // each line loses 60 dB per decay time
    for (size_t i = 0; i < lossTo.size(); ++i) lossTo[i] = std::pow(10.0, -3.0 * length_[i] / (seconds * sr_));
    if (jump_) { loss_ = lossTo; damping_ = dampTo; gain_ = gainTo; jump_ = false; }
    for (size_t i = 0; i < lossTo.size(); ++i) lossStep[i] = (lossTo[i] - loss_[i]) / n;
    const double dampStep = (dampTo - damping_) / n, gainStep = (gainTo - gain_) / n;
    const double hp = lowpass(v.low, sr_), springLp = lowpass(4200.0, sr_);
    const double lfoStep = 0.7 / sr_, wobble = 0.00012 * sr_;
    const bool spring = type_ == static_cast<int>(ReverbType::Spring);

    for (int i = 0; i < n; ++i) {
        const double in = send_.next() * (nch > 1 ? 0.5 * (ch[0][i] + ch[1][i]) : ch[0][i]);
        inHigh_ += hp * (in - inHigh_);
        pre_.push(static_cast<float>(in - inHigh_));
        double x = pre_.at(preDelay_);
        if (spring) { // stretched all-pass chain: low notes arrive later, the spring's chirp
            for (int s = 0; s < kSpring; ++s) {
                auto& z = springState_[static_cast<size_t>(s * stretch_ + springPos_)];
                const double o = 0.6 * x + z;
                z = x - 0.6 * o;
                x = o;
            }
            if (++springPos_ == stretch_) springPos_ = 0;
            springLow_ += springLp * (x - springLow_);
            springLow2_ += springLp * (springLow_ - springLow2_);
            x = 1.6 * springLow2_;
        }
        for (size_t d = 0; d < diffusers_.size(); ++d) {
            const double old = diffusers_[d].at(static_cast<int>(diffLength_[d]) - 1);
            const double w = x + v.diffusion * old;
            diffusers_[d].push(static_cast<float>(w));
            x = old - v.diffusion * w;
        }
        damping_ += dampStep;
        gain_ += gainStep;
        std::array<double, kLines> y;
        for (size_t l = 0; l < y.size(); ++l) {
            const double lfo = std::sin(kTwoPi * (phase_ + 0.125 * static_cast<double>(l)));
            const double r = lines_[l].read(length_[l] - 2.0 + wobble * lfo) * (loss_[l] += lossStep[l]);
            damp_[l] += damping_ * (r - damp_[l]);
            y[l] = damp_[l];
        }
        phase_ += lfoStep;
        if (phase_ >= 1.0) phase_ -= 1.0;
        const double act = active_.next(), wet = wet_.next() * act * (gate != nullptr ? static_cast<double>(gate[i]) : 1.0);
        const float dry = dry_.next();
        const double left = y[0] - y[2] + y[4] - y[6], right = y[1] - y[3] + y[5] - y[7];
        // Hadamard matrix: lossless mixing of the eight lines.
        for (size_t span = 1; span < y.size(); span *= 2)
            for (size_t a = 0; a < y.size(); a += 2 * span)
                for (size_t b = a; b < a + span; ++b) { const double p = y[b], q = y[b + span]; y[b] = p + q; y[b + span] = p - q; }
        for (size_t l = 0; l < y.size(); ++l) lines_[l].push(static_cast<float>(y[l] * 0.35355339059327373 + (l % 2 ? -x : x)));
        if (nch > 1) {
            ch[0][i] = dry * ch[0][i] + static_cast<float>(wet * gain_ * left);
            ch[1][i] = dry * ch[1][i] + static_cast<float>(wet * gain_ * right);
        } else {
            ch[0][i] = dry * ch[0][i] + static_cast<float>(wet * gain_ * 0.7 * (left + right));
        }
    }
    loss_ = lossTo;
    damping_ = dampTo;
    gain_ = gainTo;
}

} // namespace nightrig::pedals
