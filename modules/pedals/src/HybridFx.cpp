#include "nightrig/pedals/HybridFx.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::pedals {

static constexpr double kDecades = 6.907755; // time constants in a fall of 60 dB
static constexpr double kHair = 1e-7; // keeps a position that is a rounding error short of the beat on it
static double rate(double seconds, double fs) noexcept { return 1.0 - std::exp(-1.0 / (seconds * fs)); }

// --- Note layer -------------------------------------------------------------
namespace {
/** One layer sound as data. sustain: 1 = holds the first level while the note rings, 0 = follows its decay. */
struct LayerVoice {
    int transpose; double detune, vibrato, pulse, sustain, dark, bright, gain;
    std::array<double, NoteLayer::kPartials> ratio{}, amount{}; // sums of sines instead of saws where given
};
constexpr std::array<LayerVoice, static_cast<size_t>(LayerType::kCount)> kLayers = { {
    { 0,  0.0030, 0.0022, 0.0,  0.85, 700.0,  7000.0, 0.62 },  // Strings
    { 12, 0.0034, 0.0026, 0.0,  0.85, 1200.0, 9000.0, 0.60 },  // High Strings
    { 0,  0.0065, 0.0008, 0.0,  0.35, 500.0, 14000.0, 0.62 },  // Saw Synth
    { 12, 0.0,    0.0,    0.25, 0.25, 1500.0, 16000.0, 0.42 }, // Chip
    { 0,  0.0006, 0.0,    0.0,  0.90, 700.0, 14000.0, 1.05, { 1, 2, 3, 4, 5, 6, 8, 10 }, { 0.62, 0.62, 0.20, 0.24, 0.14, 0.07, 0.05, 0.03 } }, // Dark Organ
    // Partials a little flat of the harmonics from the third on: metallic, yet clearly pitched.
    { 0,  0.0008, 0.0,    0.0,  0.75, 1500.0, 20000.0, 1.20, { 1, 2, 2.951, 3.951, 4.951, 5.951, 6.951, 7.951 }, { 0.80, 0.10, 0.13, 0.11, 0.11, 0.045, 0.040, 0.035 } }, // Bell
} };
/** Correction that rounds the corner of a saw or pulse at a jump (two-sample polynomial). */
double corner(double t, double dt) noexcept {
    if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
    return 0.0;
}
} // namespace

double NoteLayer::releaseSeconds(double release) noexcept { return 0.28 * std::pow(28.0, release); }

void NoteLayer::prepare(double sampleRate) {
    sr_ = sampleRate;
    decimate_ = std::max(1, static_cast<int>(sr_ / 22000.0));
    slowRate_ = sr_ / decimate_;
    listenEvery_ = static_cast<int>(slowRate_ * 0.0015);
    for (int i = 0; i < kNotes; ++i) {
        const double hz = 440.0 * std::pow(2.0, (kLowest + i - 69) / 12.0);
        const double r = std::exp(-kTwoPi * 0.018 * hz / slowRate_);
        voices_[static_cast<size_t>(i)].pole = std::polar(r, kTwoPi * hz / slowRate_);
        voices_[static_cast<size_t>(i)].feed = 1.0 - r;
    }
    active_.prepare(sr_, 0.030);
    level_.prepare(sr_, 0.030);
    cutoff_.prepare(sr_, 0.050);
    direct_.prepare(sr_, 0.030);
    clear();
}

void NoteLayer::clear() noexcept {
    for (size_t i = 0; i < voices_.size(); ++i) {
        auto& v = voices_[i];
        v.z1 = v.z2 = 0.0;
        v.magnitude = v.peak = v.target = v.env = 0.0;
        v.seen = v.hidden = 0; v.held = false;
        // Spread start phases so that a chord does not begin as one spike; fixed, so renders repeat.
        v.phase[0] = std::fmod(0.6180339887 * static_cast<double>(i + 1), 1.0);
        v.phase[1] = std::fmod(0.7548776662 * static_cast<double>(i + 1), 1.0);
        for (size_t s = 0; s < 2; ++s) for (size_t h = 0; h < kPartials; ++h) v.partial[s][h] = std::fmod(0.6180339887 * static_cast<double>((i + 1) * (h + 1) + 7 * s), 1.0);
        v.drift = std::fmod(0.5698402910 * static_cast<double>(i + 1), 1.0);
    }
    low1_ = {}; low2_ = {};
    sum_ = wobble_ = 0.0; count_ = sinceListen_ = 0;
    ringing_ = false;
}

void NoteLayer::reset(bool on, int type) noexcept {
    clear();
    type_ = type;
    active_.setImmediate(on ? 1.0f : 0.0f);
    snap_ = first_ = true;
}

// Picks the notes: a semitone band counts when it beats its neighbours, is loud enough next to
// the loudest one, and is more than the overtones that lower notes explain.
void NoteLayer::listen() noexcept {
    static constexpr std::array<std::pair<int, double>, 7> kOvertones = { { { 12, 1.10 }, { 19, 1.10 }, { 24, 1.00 }, { 28, 0.90 }, { 31, 0.60 }, { 34, 0.60 }, { 36, 0.50 } } };
    double loudest = 0.0;
    for (auto& v : voices_) { v.magnitude = 2.0 * std::abs(v.z2); loudest = std::max(loudest, v.magnitude); }
    std::array<int, kVoices> chosen{};
    int used = 0;
    const auto& sound = kLayers[static_cast<size_t>(type_)];
    for (int i = 0; i < kNotes; ++i) {
        auto& v = voices_[static_cast<size_t>(i)];
        const double left = i > 0 ? voices_[static_cast<size_t>(i - 1)].magnitude : 0.0, right = i + 1 < kNotes ? voices_[static_cast<size_t>(i + 1)].magnitude : 0.0;
        double explained = 0.0, single = 0.0; // by all lower notes, by the likeliest one
        for (const auto& [up, share] : kOvertones) if (i >= up) {
            const double part = share * voices_[static_cast<size_t>(i - up)].magnitude;
            explained += part; single = std::max(single, part);
        }
        const bool stands = v.magnitude > 0.0015 && v.magnitude >= left && v.magnitude >= right && v.magnitude > 0.10 * loudest && v.magnitude > explained;
        v.hidden = single > 1.8 * v.magnitude ? v.hidden + 1 : 0;
        v.seen = stands ? std::min(v.seen + 1, 1000) : 0;
        if (v.seen >= 8) { v.held = true; v.peak = std::max(v.peak, v.magnitude); }
        else if (v.held && (v.magnitude < std::max(0.0012, 0.12 * v.peak) || 3.0 * v.magnitude < std::max(left, right) || v.hidden > 40)) { // faded, only a neighbour's onset, or an overtone that spoke first
            v.held = false; v.peak = 0.0; }
        v.target = 0.0;
        if (!v.held) continue;
        // Softer notes come up a little, as a player of the second part would do.
        v.target = std::pow(sound.sustain * v.peak + (1.0 - sound.sustain) * v.magnitude, 0.75);
        if (used < kVoices) chosen[static_cast<size_t>(used++)] = i;
        else { // full: the quietest makes room
            int quiet = 0;
            for (int k = 1; k < kVoices; ++k) if (voices_[static_cast<size_t>(chosen[static_cast<size_t>(k)])].target < voices_[static_cast<size_t>(chosen[static_cast<size_t>(quiet)])].target) quiet = k;
            auto& q = voices_[static_cast<size_t>(chosen[static_cast<size_t>(quiet)])];
            if (q.target < v.target) { q.target = 0.0; chosen[static_cast<size_t>(quiet)] = i; } else v.target = 0.0;
        }
    }
}

// Runs every 1.5 ms of audio, wherever the host cuts its blocks: note choice, vibrato and filter.
void NoteLayer::control() noexcept {
    listen();
    const auto& sound = kLayers[static_cast<size_t>(type_)];
    const int period = listenEvery_ * decimate_;
    wobble_ += period / sr_;
    for (int k = 0; k < kNotes; ++k) {
        auto& v = voices_[static_cast<size_t>(k)];
        if (v.target <= 0.0 && v.env <= 0.0) continue;
        const double hz = 440.0 * std::pow(2.0, (kLowest + k + sound.transpose - 69) / 12.0), speed = 4.6 + 1.3 * v.drift;
        for (int s = 0; s < 2; ++s) {
            const double bend = (s == 0 ? -sound.detune : sound.detune) * (0.6 + 0.8 * v.drift) + sound.vibrato * std::sin(kTwoPi * (speed * wobble_ + v.drift + 0.37 * s));
            v.step[s] = std::min(0.45, hz * (1.0 + bend) / sr_);
        }
    }
    cut_ = lowpass(std::exp(static_cast<double>(cutoff_.skip(period))));
}

double NoteLayer::lowpass(double hz) const noexcept { return 1.0 - std::exp(-kTwoPi * std::min(hz, 0.45 * sr_) / sr_); }

void NoteLayer::play(float* const* ch, int nch, int from, int to, double up, double down) noexcept {
    const auto& sound = kLayers[static_cast<size_t>(type_)];
    const int n = to - from;
    if (n <= 0) return;
    std::array<std::array<double, 32>, 2> out{};
    ringing_ = false;
    for (auto& v : voices_) {
        if (v.target <= 0.0 && v.env < 1e-6) { v.env = 0.0; continue; }
        ringing_ = true;
        if (sound.ratio[0] > 0.0) {
            std::array<double, 32> env;
            for (int i = 0; i < n; ++i) { v.env += (v.target > v.env ? up : down) * (v.target - v.env); env[static_cast<size_t>(i)] = v.env; }
            for (size_t s = 0; s < 2; ++s) for (size_t h = 0; h < kPartials; ++h) {
                const double turn = v.step[s] * sound.ratio[h];
                if (turn > 0.45) break;
                double& p = v.partial[s][h];
                double re = std::cos(kTwoPi * p) * sound.amount[h], im = std::sin(kTwoPi * p) * sound.amount[h];
                const double cr = std::cos(kTwoPi * turn), ci = std::sin(kTwoPi * turn);
                for (int i = 0; i < n; ++i) {
                    out[s][static_cast<size_t>(i)] += env[static_cast<size_t>(i)] * im;
                    const double r = re * cr - im * ci; im = re * ci + im * cr; re = r;
                }
                p += n * turn; p -= std::floor(p);
            }
            continue;
        }
        for (int i = 0; i < n; ++i) {
            v.env += (v.target > v.env ? up : down) * (v.target - v.env);
            for (size_t s = 0; s < 2; ++s) {
                double& p = v.phase[s];
                p += v.step[s];
                if (p >= 1.0) p -= 1.0;
                double y = 2.0 * p - 1.0 - corner(p, v.step[s]);
                if (sound.pulse > 0.0) { // a pulse is the difference of two saws
                    double q = p + sound.pulse; if (q >= 1.0) q -= 1.0;
                    y -= 2.0 * q - 1.0 - corner(q, v.step[s]);
                }
                out[s][static_cast<size_t>(i)] += v.env * y;
            }
        }
    }
    for (int i = 0; i < n; ++i) {
        const double g = level_.next() * active_.next();
        const float keep = direct_.next();
        double y[2];
        for (size_t s = 0; s < 2; ++s) {
            low1_[s] += cut_ * (out[s][static_cast<size_t>(i)] - low1_[s]);
            low2_[s] += cut_ * (low1_[s] - low2_[s]);
            y[s] = g * low2_[s];
        }
        const int at = from + i;
        for (int c = 0; c < nch; ++c) ch[c][at] *= keep;
        if (nch > 1) {
            ch[0][at] += static_cast<float>(0.85 * y[0] + 0.35 * y[1]);
            ch[1][at] += static_cast<float>(0.35 * y[0] + 0.85 * y[1]);
        } else ch[0][at] += static_cast<float>(0.7 * (y[0] + y[1]));
    }
}

void NoteLayer::process(const double* key, float* const* ch, int nch, int n, bool on, int type, double swell, double release, double tone, double level, double direct) noexcept {
    direct_.setTarget(on ? static_cast<float>(direct) : 1.0f); // stays put while the layer changes its sound
    if (first_) { direct_.setImmediate(direct_.target()); first_ = false; }
    if (!active_.isSmoothing() && active_.current() <= 0.0f) {
        ringing_ = false;
        if (!on && !direct_.isSmoothing()) return;
        clear();
        type_ = type;
        snap_ = true;
    }
    active_.setTarget(on && type == type_ ? 1.0f : 0.0f);
    const auto& sound = kLayers[static_cast<size_t>(type_)];
    level_.setTarget(static_cast<float>(sound.gain * 2.2 * level * level)); // 5 = about 5 dB below the instrument
    cutoff_.setTarget(static_cast<float>(std::log(sound.dark * std::pow(sound.bright / sound.dark, tone))));
    if (snap_) {
        level_.setImmediate(level_.target()); cutoff_.setImmediate(cutoff_.target());
        cut_ = lowpass(std::exp(static_cast<double>(cutoff_.current())));
        snap_ = false;
    }
    const double up = rate(0.004 * std::pow(250.0, swell), sr_), down = rate(releaseSeconds(release) / kDecades, sr_); // swell 4 ms..1 s

    int played = 0;
    for (int i = 0; i < n; ++i) {
        sum_ += key[i];
        if (++count_ < decimate_) continue;
        const double x = sum_ / decimate_;
        sum_ = 0.0; count_ = 0;
        for (auto& v : voices_) {
            const double pr = v.pole.real(), pi = v.pole.imag(); // written out: std::complex products check for NaN
            const double ar = pr * v.z1.real() - pi * v.z1.imag() + v.feed * x, ai = pr * v.z1.imag() + pi * v.z1.real();
            const double br = pr * v.z2.real() - pi * v.z2.imag() + v.feed * ar, bi = pr * v.z2.imag() + pi * v.z2.real() + v.feed * ai;
            v.z1 = { ar, ai }; v.z2 = { br, bi };
        }
        if (++sinceListen_ < listenEvery_) continue;
        sinceListen_ = 0;
        play(ch, nch, played, i + 1, up, down);
        played = i + 1;
        control();
    }
    play(ch, nch, played, n, up, down);
}

// --- Lo-fi ------------------------------------------------------------------
void LoFi::prepare(double sampleRate) { sr_ = sampleRate; mix_.prepare(sr_, 0.020); bits_.prepare(sr_, 0.030); }
void LoFi::reset(bool on) noexcept { mix_.setImmediate(on ? 1.0f : 0.0f); held_ = {}; phase_ = 1.0; snap_ = true; }

void LoFi::process(float* const* ch, int nch, int n, bool on, double bits, double hz, double mix) noexcept {
    mix_.setTarget(on ? static_cast<float>(mix) : 0.0f);
    bits_.setTarget(static_cast<float>(bits));
    if (snap_) { mix_.setImmediate(mix_.target()); bits_.setImmediate(bits_.target()); snap_ = false; }
    if (!mix_.isSmoothing() && mix_.current() <= 0.0f) { phase_ = 1.0; return; }
    const double step = std::min(1.0, hz / sr_);
    for (int i = 0; i < n; ++i) {
        const double m = mix_.next(), levels = std::exp2(static_cast<double>(bits_.next()) - 1.0);
        phase_ += step;
        const bool take = phase_ >= 1.0;
        if (take) phase_ -= std::floor(phase_);
        for (int c = 0; c < nch; ++c) {
            double& h = held_[static_cast<size_t>(c)];
            if (take) h = std::round(static_cast<double>(ch[c][i]) * levels) / levels;
            ch[c][i] += static_cast<float>(m * (h - ch[c][i]));
        }
    }
}

Beat beatAt(const ProcessContext& ctx, int offset, double sampleRate) noexcept {
    Beat b;
    if (ctx.bpm > 1e-3 && ctx.bpm < 1e4) b.bpm = ctx.bpm; // false for NaN; a tempo near 0 would make an endless beat
    b.playing = ctx.playing && b.bpm > 0.0 && std::fabs(ctx.beat) < 1e7; // false for NaN
    if (b.playing) b.position = ctx.beat + offset * b.bpm / (60.0 * sampleRate);
    return b;
}

// --- Chopper ----------------------------------------------------------------
void Chopper::prepare(double sampleRate) {
    sr_ = sampleRate;
    for (auto& l : lines_) l.prepare(static_cast<int>(2.0 * kMaxBeats * 60.0 / kMinBpm * sr_) + 16);
    active_.prepare(sr_, 0.012);
    mix_.prepare(sr_, 0.030);
    shape_.prepare(sr_, 0.030);
}

void Chopper::reset(bool on, int type) noexcept {
    for (auto& l : lines_) l.clear();
    type_ = type;
    position_ = 0.0;
    now_ = before_ = Slice{};
    blend_ = 1.0;
    active_.setImmediate(on ? 1.0f : 0.0f);
    snap_ = true;
}

/** Starts reading the slice at the current position; the one before fades out if it was cut short. */
void Chopper::startSlice(double step, bool fadeOver) noexcept {
    if (fadeOver) { before_ = now_; blend_ = 0.0; }
    const double where = position_ / beats_ + kHair;
    now_.number = std::floor(where);
    now_.phase = std::clamp(where - now_.number, 0.0, 1.0);
    now_.length = std::max(16, static_cast<int>(beats_ / step));
    now_.age = static_cast<int>(now_.phase * beats_ / step);
    now_.repeats = 2 + static_cast<int>(shape_.current() * 6.0 + 0.5);
    now_.valid = true;
}

/** Gain and delay of a slice at its present age. */
Chopper::Read Chopper::readOf(const Slice& slice, double shape) const noexcept {
    const double edge = 0.003 * sr_;
    const auto fade = [edge](double k, double length) { // rounded ends for a piece of sound
        const double t = std::clamp(std::min(k + 0.5, length - k - 0.5) / std::min(edge, 0.5 * length), 0.0, 1.0);
        return t * t * (3.0 - 2.0 * t);
    };
    const int k = std::min(slice.age, slice.length - 1);
    switch (static_cast<ChopType>(type_)) {
        case ChopType::Reverse: // the slice before this one, from its end to its start; Shape: swells into the next beat
            return { fade(k, slice.length) * (1.0 - shape + shape * std::pow(slice.phase, 1.5)), 2.0 * k + 1.0 };
        case ChopType::Stutter: { // the first part of the slice again and again; Shape: how often
            const int piece = std::max(8, slice.length / slice.repeats), at = k % piece;
            return { k < piece * slice.repeats ? fade(at, piece) : 0.0, static_cast<double>(k - at) }; // a few samples can remain
        }
        case ChopType::Scratch: // the hand pulls the record back and lets it catch up
            return { 1.0, 0.45 * shape * slice.length * (0.5 - 0.5 * std::cos(kTwoPi * slice.phase)) };
        case ChopType::Pulse:
        default: { // opens on the beat, closes halfway
            const double t = std::clamp((0.55 - slice.phase) / 0.15, 0.0, 1.0), u = std::min(1.0, (slice.age + 1) / edge), open = u * u * (3.0 - 2.0 * u);
            return { 1.0 - shape * (1.0 - open * t * t * (3.0 - 2.0 * t)), 0.0 };
        }
    }
}

void Chopper::process(float* const* ch, int nch, int n, bool on, int type, double beats, double shape, double mix, const Beat& beat) noexcept {
    mix_.setTarget(static_cast<float>(mix));
    shape_.setTarget(static_cast<float>(shape));
    if (snap_) { // right after a reset: start with the present settings, also the slice length
        for (auto* s : { &mix_, &shape_ }) s->setImmediate(s->target());
        beats_ = beats; snap_ = false;
    }
    if (!active_.isSmoothing() && active_.current() <= 0.0f) {
        type_ = type; beats_ = beats;
        now_.valid = false; blend_ = 1.0;
        if (!on) { // keep recording, so that Reverse has something to play at once
            position_ = 0.0;
            for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) lines_[static_cast<size_t>(c)].push(ch[c][i]);
            return;
        }
    }
    // A new pattern waits until the old one has faded to the direct sound.
    active_.setTarget(on && type == type_ && std::fabs(beats - beats_) < 1e-9 ? 1.0f : 0.0f);
    if (!now_.valid) beats_ = beats;
    const double bpm = beat.bpm > 0.0 ? std::clamp(beat.bpm, kMinBpm, kMaxBpm) : kFallbackBpm;
    const double step = bpm / (60.0 * sr_);
    double follow = 0.0; // small differences to the host, from tempo ramps or rounding, are taken up gradually
    if (beat.playing && std::isfinite(beat.position) && beat.bpm >= kMinBpm && beat.bpm <= kMaxBpm) {
        const double off = beat.position - position_;
        if (!now_.valid) position_ = beat.position;
        else if (std::fabs(off) > 0.010 * sr_ * step) { // a jump in the song
            if (blend_ >= 1.0) { position_ = beat.position; startSlice(step, true); }
        } else follow = std::clamp(0.05 * off / 32.0, -0.5 * step, 0.5 * step); // never backwards
    }
    if (!now_.valid) startSlice(step, false);
    const double blendStep = 1.0 / (0.005 * sr_);
    for (int i = 0; i < n; ++i) {
        const double where = position_ / beats_ + kHair;
        if (where >= now_.number + 1.0 || where < now_.number) startSlice(step, now_.age < now_.length - 1 && blend_ >= 1.0);
        now_.phase = std::clamp(where - now_.number, 0.0, 1.0);
        const double s = shape_.next(), act = active_.next(), m = act * act * (3.0 - 2.0 * act) * mix_.next();
        const auto read = readOf(now_, s);
        const bool blending = blend_ < 1.0;
        const auto old = blending ? readOf(before_, s) : read;
        for (int c = 0; c < nch; ++c) {
            auto& line = lines_[static_cast<size_t>(c)];
            const float x = ch[c][i];
            line.push(x);
            const auto sound = [&](const Read& r) {
                return r.gain * static_cast<double>(r.delay < 0.5 ? x : static_cast<ChopType>(type_) == ChopType::Scratch ? line.read(std::max(1.0, r.delay)) : line.at(static_cast<int>(r.delay)));
            };
            double y = sound(read);
            if (blending) { const double o = sound(old); y = o + blend_ * blend_ * (3.0 - 2.0 * blend_) * (y - o); }
            ch[c][i] = static_cast<float>(x + m * (y - x));
        }
        ++now_.age;
        if (blending) {
            blend_ = std::min(1.0, blend_ + blendStep);
            ++before_.age;
            before_.phase = std::min(1.0, before_.phase + step / beats_);
        }
        position_ += step + follow;
    }
}

} // namespace nightrig::pedals
