#include "nightrig/acousticfx/AcousticVoice.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::acousticfx {

static double rate(double seconds, double fs) noexcept { return 1.0 - std::exp(-1.0 / (seconds * fs)); }
static double lowpass(double hz, double fs) noexcept { return 1.0 - std::exp(-kTwoPi * std::min(hz, 0.45 * fs) / fs); }
static double smooth(double t) noexcept { return t * t * (3.0 - 2.0 * t); }

const std::array<InstrumentModel, kNumInstruments>& instruments() noexcept {
    using F = Family;
    // body.type: 0 Steel, 1 Nylon, 2 Mandolin, 3 Banjo, 4 Harp, 5 Dulcimer, 6 Violin, 7 Cello, 8 Brass, 9 Reed
    // mute.type: 0 Straight, 1 Cup, 2 Stem, 3 Bucket, 4 Plunger, 5 Sordino, 6 Practice
    // reverb.type: 0 Spring, 1 Room, 2 Plate, 3 Hall
    static const std::array<InstrumentModel, kNumInstruments> models = { {
        { "Steel Guitar", "Close mic, less boom, clear strings", F::Plucked, 180, 3200, 8000, 3500,
          { { "voice.warmth", 4.0f }, { "voice.presence", 6.0f }, { "voice.air", 6.2f }, { "voice.tame", 4.0f }, { "comp.on", 1 }, { "comp.sustain", 1.0f }, { "comp.level", 5.8f }, { "comp.mix", 5.0f }, { "body.type", 0 }, { "body.mix", 4.5f },
            { "harmony.type", 3 }, { "harmony.level", 3.5f }, { "reverb.on", 1 }, { "reverb.type", 2 }, { "reverb.decay", 1.6f }, { "reverb.mix", 1.2f } } },
        { "Nylon Guitar", "Round and close, in a small hall", F::Plucked, 160, 2200, 7000, 3000,
          { { "voice.warmth", 5.8f }, { "voice.attack", 4.6f }, { "voice.tame", 4.0f }, { "body.on", 1 }, { "body.type", 1 }, { "body.mix", 4.0f }, { "strings.type", 1 }, { "strings.key", 4 },
            { "reverb.on", 1 }, { "reverb.type", 3 }, { "reverb.decay", 1.8f }, { "reverb.tone", 4.0f }, { "reverb.mix", 1.5f } } },
        { "Mandolin & Banjo", "Bright picking with bounce", F::Plucked, 320, 3600, 9000, 4500,
          { { "voice.warmth", 5.6f }, { "voice.attack", 5.8f }, { "voice.tame", 2.0f }, { "comp.on", 1 }, { "comp.sustain", 3.0f }, { "comp.level", 6.0f }, { "body.on", 1 }, { "body.type", 2 }, { "body.mix", 3.5f },
            { "delay.on", 1 }, { "delay.time", 110.0f }, { "delay.feedback", 1.0f }, { "delay.mix", 1.0f }, { "reverb.on", 1 }, { "reverb.type", 1 }, { "reverb.decay", 0.7f }, { "reverb.mix", 1.4f } } },
        { "Harp", "Every string free to ring, wide hall", F::Plucked, 200, 2600, 8000, 5000,
          { { "voice.air", 5.6f }, { "voice.width", 6.0f }, { "body.type", 4 }, { "body.mix", 3.0f }, { "strings.on", 1 }, { "strings.type", 2 }, { "strings.decay", 3.5f }, { "strings.level", 2.2f },
            { "reverb.on", 1 }, { "reverb.type", 3 }, { "reverb.decay", 2.8f }, { "reverb.mix", 2.0f } } },
        { "Cimbalom", "Hammered strings in a ringing box", F::Plucked, 240, 3000, 8500, 5500,
          { { "voice.warmth", 5.6f }, { "voice.attack", 5.6f }, { "body.on", 1 }, { "body.type", 5 }, { "body.mix", 2.0f }, { "strings.on", 1 }, { "strings.type", 4 }, { "strings.decay", 2.2f }, { "strings.level", 1.5f },
            { "reverb.on", 1 }, { "reverb.type", 1 }, { "reverb.decay", 1.1f }, { "reverb.mix", 1.2f } } },
        { "Violin & Viola", "Sweet top, no scratch", F::Bowed, 350, 2800, 8000, 4500,
          { { "voice.warmth", 5.8f }, { "voice.presence", 4.7f }, { "voice.tame", 4.5f }, { "body.on", 1 }, { "body.type", 6 }, { "body.mix", 3.0f }, { "mute.type", 5 },
            { "reverb.on", 1 }, { "reverb.type", 3 }, { "reverb.decay", 2.2f }, { "reverb.mix", 1.8f } } },
        { "Cello & Contrabass", "Deep wood and a singing middle", F::Bowed, 130, 1500, 6000, 3000,
          { { "voice.warmth", 6.0f }, { "voice.presence", 5.5f }, { "voice.tame", 3.5f }, { "comp.on", 1 }, { "comp.sustain", 2.0f }, { "comp.level", 6.3f }, { "body.on", 1 }, { "body.type", 7 }, { "body.mix", 3.0f }, { "mute.type", 5 }, { "harmony.type", 0 },
            { "reverb.on", 1 }, { "reverb.type", 3 }, { "reverb.decay", 2.0f }, { "reverb.tone", 4.0f }, { "reverb.mix", 1.6f } } },
        { "String Section", "One player becomes a section", F::Bowed, 250, 2500, 8000, 4000,
          { { "voice.warmth", 5.6f }, { "voice.tame", 3.5f }, { "voice.width", 6.0f }, { "body.type", 6 }, { "mute.type", 5 }, { "ensemble.on", 1 }, { "ensemble.players", 6 }, { "ensemble.detune", 4.5f }, { "ensemble.mix", 6.0f },
            { "reverb.on", 1 }, { "reverb.type", 3 }, { "reverb.decay", 2.6f }, { "reverb.mix", 2.2f } } },
        { "Trumpet", "Bright bell with a plate behind it", F::Brass, 400, 2400, 7000, 6000,
          { { "voice.warmth", 5.8f }, { "voice.presence", 4.8f }, { "comp.on", 1 }, { "comp.sustain", 2.5f }, { "comp.level", 6.5f }, { "body.type", 8 }, { "mute.type", 2 }, { "drive.type", 0 }, { "drive.on", 1 }, { "drive.gain", 3.0f },
            { "reverb.on", 1 }, { "reverb.type", 2 }, { "reverb.decay", 1.5f }, { "reverb.mix", 1.5f } } },
        { "Trombone & Horn", "Broad and noble, set back in the hall", F::Brass, 220, 1600, 6000, 5000,
          { { "voice.warmth", 6.0f }, { "voice.attack", 4.6f }, { "comp.on", 1 }, { "comp.sustain", 2.0f }, { "comp.level", 6.6f }, { "body.on", 1 }, { "body.type", 8 }, { "body.size", 7.0f }, { "body.mix", 2.5f }, { "mute.type", 3 },
            { "reverb.on", 1 }, { "reverb.type", 3 }, { "reverb.decay", 2.4f }, { "reverb.tone", 4.0f }, { "reverb.mix", 2.0f } } },
        { "Brass Section", "Tight stabs, more players, extra weight", F::Brass, 260, 2400, 7500, 6000,
          { { "voice.attack", 6.2f }, { "voice.presence", 5.6f }, { "voice.width", 6.0f }, { "comp.on", 1 }, { "comp.sustain", 4.0f }, { "comp.level", 7.0f }, { "drive.on", 1 }, { "drive.type", 1 }, { "drive.gain", 3.0f }, { "drive.mix", 5.0f }, { "mute.type", 1 },
            { "ensemble.on", 1 }, { "ensemble.players", 2 }, { "ensemble.detune", 2.5f }, { "ensemble.mix", 4.5f }, { "reverb.on", 1 }, { "reverb.type", 1 }, { "reverb.decay", 0.9f }, { "reverb.mix", 1.6f } } },
        { "Saxophone", "Warm microphone, breath under control", F::Woodwind, 280, 2000, 7000, 4500,
          { { "voice.warmth", 5.8f }, { "voice.presence", 5.4f }, { "voice.tame", 3.5f }, { "comp.on", 1 }, { "comp.sustain", 3.0f }, { "body.type", 9 }, { "drive.on", 1 }, { "drive.type", 1 }, { "drive.gain", 3.0f }, { "drive.mix", 6.0f },
            { "delay.on", 1 }, { "delay.time", 320.0f }, { "delay.feedback", 2.5f }, { "delay.tone", 3.0f }, { "delay.mix", 0.9f }, { "reverb.on", 1 }, { "reverb.type", 2 }, { "reverb.decay", 1.8f }, { "reverb.mix", 1.5f } } },
        { "Flute & Recorder", "Airy, soft edges, long hall", F::Woodwind, 450, 2600, 9000, 5000,
          { { "voice.warmth", 5.8f }, { "voice.air", 5.6f }, { "voice.tame", 3.0f }, { "body.type", 9 }, { "reverb.on", 1 }, { "reverb.type", 3 }, { "reverb.decay", 3.0f }, { "reverb.mix", 2.2f } } },
        { "Clarinet & Oboe", "Dark reed, quiet keys", F::Woodwind, 300, 1800, 7000, 4000,
          { { "voice.warmth", 5.6f }, { "voice.presence", 4.8f }, { "voice.tame", 3.5f }, { "voice.attack", 4.6f }, { "body.on", 1 }, { "body.type", 9 }, { "body.mix", 1.8f },
            { "reverb.on", 1 }, { "reverb.type", 3 }, { "reverb.decay", 1.8f }, { "reverb.mix", 1.7f } } },
        { "Accordion", "Musette reeds beating against each other", F::Folk, 260, 2200, 7500, 4500,
          { { "voice.warmth", 5.8f }, { "voice.presence", 4.7f }, { "voice.tame", 2.5f }, { "body.on", 1 }, { "body.type", 9 }, { "body.mix", 2.0f }, { "ensemble.on", 1 }, { "ensemble.type", 2 }, { "ensemble.detune", 5.0f }, { "ensemble.width", 6.0f }, { "ensemble.mix", 5.0f },
            { "reverb.on", 1 }, { "reverb.type", 1 }, { "reverb.decay", 0.9f }, { "reverb.mix", 1.4f } } },
        { "Harmonica", "Bullet microphone into a small amp", F::Folk, 320, 1700, 6000, 5000,
          { { "voice.warmth", 6.0f }, { "voice.presence", 5.6f }, { "comp.on", 1 }, { "comp.sustain", 3.5f }, { "body.type", 9 }, { "mute.type", 4 }, { "mute.motion", 8.0f }, { "drive.on", 1 }, { "drive.type", 2 }, { "drive.gain", 5.0f },
            { "mod.type", 3 }, { "mod.rate", 5.5f }, { "delay.on", 1 }, { "delay.time", 130.0f }, { "delay.feedback", 1.0f }, { "delay.mix", 1.2f }, { "reverb.on", 1 }, { "reverb.type", 0 }, { "reverb.decay", 1.8f }, { "reverb.mix", 1.5f } } },
    } };
    return models;
}

const std::array<pedals::DriveModel, kNumAcousticDrives>& acousticDriveModels() noexcept {
    static const std::array<pedals::DriveModel, kNumAcousticDrives> models = { {
        //                inLow bass gmin gmax  k+    k-   clean rect g2   k2+   k2-   bell  dB   dark    bright  trim   hold
        { "Ribbon Mic",   20e3,  10,  0,   22, 1.40, 1.40, 0.0, 0.0, 0,  0.0,  0.0,   240, 2.0, 3500, 14000, -9.5, 0.65 },
        { "Tube Mic",     20e3,  14,  3,   28, 1.20, 0.65, 0.4, 0.0, 0,  0.0,  0.0,  7000, 2.0, 4000, 22000, -10.5, 0.35 },
        { "Bullet Mic",   20e3, 160,  6,   36, 0.50, 0.42, 0.0, 0.0, 6,  0.60, 0.50, 1900, 7.0, 1500,  6000, -6.0, 0.10 },
        { "Folk Amp",     20e3,  70,  4,   34, 0.90, 0.60, 0.2, 0.0, 4,  0.80, 0.80,  650, 3.0, 1800,  8000, -9.5, 0.12 },
    } };
    return models;
}

// --- Voice --------------------------------------------------------------------
void AcousticVoice::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    for (auto* s : { &warmth_, &presence_, &air_, &attack_, &tame_, &width_ }) s->prepare(sr_, 0.030);
    for (auto& s : hz_) s.prepare(sr_, 0.050);
    fastUp_ = rate(0.0008, sr_); fastDown_ = rate(0.030, sr_);
    slowUp_ = rate(0.030, sr_); slowDown_ = rate(0.090, sr_);
    liftRate_ = rate(0.0015, sr_);
    highUp_ = rate(0.0015, sr_); highDown_ = rate(0.035, sr_);
    bodyUp_ = rate(0.002, sr_); bodyDown_ = rate(0.120, sr_);
    tameRate_ = rate(0.002, sr_);
}

void AcousticVoice::reset() noexcept {
    warm_ = {}; bright_ = {}; shelf_ = {}; split_ = {};
    fast_ = slow_ = lift_ = high_ = body_ = tamed_ = 0.0;
    snap_ = true;
}

void AcousticVoice::process(double* const* ch, int nch, int n, int instrument, const Knobs& k) noexcept {
    const auto turn = [](double knob) { return knob * 0.2 - 1.0; };
    warmth_.setTarget(static_cast<float>(dbToGain(9.0 * turn(k.warmth)) - 1.0));
    presence_.setTarget(static_cast<float>(dbToGain(9.0 * turn(k.presence)) - 1.0));
    air_.setTarget(static_cast<float>(dbToGain(10.0 * turn(k.air)) - 1.0));
    attack_.setTarget(static_cast<float>(12.0 * turn(k.attack)));
    tame_.setTarget(static_cast<float>(k.tame));
    width_.setTarget(static_cast<float>(turn(k.width)));
    const auto& m = instruments()[static_cast<size_t>(instrument)];
    const double hz[4] = { m.warmHz, m.presenceHz, m.airHz, 0.6 * m.tameHz }; // the gentle split starts early to be down at tameHz
    std::array<double, 4> to, step;
    for (size_t f = 0; f < 4; ++f) {
        hz_[f].setTarget(static_cast<float>(hz[f]));
        if (snap_) hz_[f].setImmediate(static_cast<float>(hz[f]));
        const double now = hz_[f].skip(n);
        to[f] = f < 2 ? std::tan(kPi * std::min(now, 0.4 * sr_) / sr_) : lowpass(now, sr_);
        if (snap_) coeff_[f] = to[f];
        step[f] = (to[f] - coeff_[f]) / n;
    }
    if (snap_) { for (auto* s : { &warmth_, &presence_, &air_, &attack_, &tame_, &width_ }) s->setImmediate(s->target()); snap_ = false; }
    constexpr double kWarm = 1.1, kBright = 1.0; // 1/Q
    for (int i = 0; i < n; ++i) {
        for (size_t f = 0; f < 4; ++f) coeff_[f] += step[f];
        const double warmth = warmth_.next(), presence = presence_.next(), air = air_.next(), attackDb = attack_.next(), tame = tame_.next(), w = width_.next();
        double level = 0.0, top = 0.0;
        for (int c = 0; c < nch; ++c) {
            const auto s = static_cast<size_t>(c);
            const double x = ch[c][i];
            level = std::max(level, std::fabs(x));
            warm_[s].tick(x, coeff_[0], kWarm);
            bright_[s].tick(x, coeff_[1], kBright);
            shelf_[s] += coeff_[2] * (x - shelf_[s]);
            ch[c][i] = x + warmth * kWarm * warm_[s].band + presence * kBright * bright_[s].band + air * (x - shelf_[s]);
            split_[s] += coeff_[3] * (ch[c][i] - split_[s]);
            top = std::max(top, std::fabs(ch[c][i] - split_[s]));
        }
        fast_ += (level > fast_ ? fastUp_ : fastDown_) * (level - fast_);
        slow_ += (level > slow_ ? slowUp_ : slowDown_) * (level - slow_);
        high_ += (top > high_ ? highUp_ : highDown_) * (top - high_);
        body_ += (level > body_ ? bodyUp_ : bodyDown_) * (level - body_);
        // Tame: noise is where the top is strong compared with the note below it.
        double cut = 0.0;
        if (tame > 0.0) cut = std::clamp(20.0 * std::log10((high_ + 1e-6) / (body_ + 1e-5)) + 8.0 + 1.6 * tame, 0.0, 1.8 * tame);
        tamed_ += tameRate_ * (cut - tamed_);
        if (tamed_ > 1e-6) { const double g = dbToGain(-tamed_) - 1.0; for (int c = 0; c < nch; ++c) ch[c][i] += g * (ch[c][i] - split_[static_cast<size_t>(c)]); }
        // Attack: an onset is where a quick level reading runs ahead of a slow one.
        constexpr double kFloor = 1e-3;
        lift_ += liftRate_ * (std::clamp((fast_ + kFloor) / (slow_ + kFloor) - 1.5, 0.0, 2.0) * 0.5 - lift_);
        const double shapeDb = attackDb * lift_;
        if (shapeDb > 0.0 || shapeDb < 0.0) { const double g = dbToGain(shapeDb); for (int c = 0; c < nch; ++c) ch[c][i] *= g; }
        if (nch > 1) {
            const double side = 0.5 * (ch[0][i] - ch[1][i]);
            ch[0][i] += w * side;
            ch[1][i] -= w * side;
        }
    }
    coeff_ = to;
}

// --- Swell --------------------------------------------------------------------
void Swell::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    active_.prepare(sr_, 0.030); mix_.prepare(sr_, 0.030);
    overtones_ = lowpass(2500.0, sr_);
    fastUp_ = rate(0.001, sr_); fastDown_ = rate(0.030, sr_);
    slowUp_ = rate(0.040, sr_); slowDown_ = rate(0.080, sr_);
}

void Swell::reset(bool on) noexcept {
    active_.setImmediate(on ? 1.0f : 0.0f);
    fast_ = slow_ = whole_ = position_ = 0.0;
    last_ = {};
    rest_ = 0; closing_ = false; armed_ = snap_ = true;
}

void Swell::process(double* const* ch, int nch, int n, bool on, double timeMs, double mix) noexcept {
    active_.setTarget(on ? 1.0f : 0.0f);
    mix_.setTarget(static_cast<float>(mix));
    if (snap_) { mix_.setImmediate(mix_.target()); snap_ = false; }
    const double rise = 1.0 / (timeMs * 0.001 * sr_), drop = 1.0 / (0.004 * sr_);
    for (int i = 0; i < n; ++i) {
        double level = 0.0, whole = 0.0;
        for (int c = 0; c < nch; ++c) { // a new note shows in its overtones, also over a ringing one
            auto& z = last_[static_cast<size_t>(c)];
            z[0] += overtones_ * (ch[c][i] - z[0]);
            const double high = ch[c][i] - z[0];
            z[1] += overtones_ * (high - z[1]);
            level = std::max(level, std::fabs(high - z[1]));
            whole = std::max(whole, std::fabs(ch[c][i]));
        }
        whole_ += (whole > whole_ ? fastUp_ : slowDown_) * (whole - whole_);
        fast_ += (level > fast_ ? fastUp_ : fastDown_) * (level - fast_);
        slow_ += (level > slow_ ? slowUp_ : slowDown_) * (level - slow_);
        if (rest_ > 0) --rest_;
        if (fast_ < 2.0 * slow_) armed_ = true;                      // the last note has settled
        if (slow_ < 1.5e-4 && fast_ < 1.5e-4 && whole_ < 3e-4) closing_ = true;           // silence, not just a dark note: wait closed for the next one
        else if (closing_ && position_ <= 0.0) closing_ = false;
        if (armed_ && rest_ == 0 && fast_ > 6e-4 && fast_ > 2.6 * slow_) { closing_ = true; armed_ = false; rest_ = static_cast<int>(0.06 * sr_); }
        position_ = std::clamp(position_ + (closing_ ? -drop : rise), 0.0, 1.0);
        const double amount = smooth(active_.next()) * mix_.next();
        if (amount > 0.0) { const double g = 1.0 - amount * (1.0 - position_ * position_ * (3.0 - 2.0 * position_)); for (int c = 0; c < nch; ++c) ch[c][i] *= g; }
    }
}

} // namespace nightrig::acousticfx
