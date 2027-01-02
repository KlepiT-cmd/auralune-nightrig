#include "nightrig/drumfx/DrumVoice.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::drumfx {

static double rate(double seconds, double fs) noexcept { return 1.0 - std::exp(-1.0 / (seconds * fs)); }
static double lowpass(double hz, double fs) noexcept { return 1.0 - std::exp(-kTwoPi * std::min(hz, 0.45 * fs) / fs); }
static double smooth(double t) noexcept { return t * t * (3.0 - 2.0 * t); }

const std::array<DrumModel, kNumDrums>& drums() noexcept {
    // reverb.type: 0 Spring, 1 Room, 2 Plate, 3 Hall, 4 Gated Room, 5 Gated Plate
    static const std::array<DrumModel, kNumDrums> models = { {
        { "Full Kit", "Glue, punch and a room around the whole kit", 5000, 20, 20000,
          { { "voice.tune", 75.0f }, { "voice.body", 5.8f }, { "voice.attack", 6.0f }, { "voice.tone", 5.6f }, { "comp.on", 1.0f }, { "comp.squash", 4.0f }, { "comp.mix", 6.0f },
            { "drive.on", 1.0f }, { "drive.type", 0.0f }, { "drive.gain", 3.0f }, { "reverb.on", 1.0f }, { "reverb.type", 1.0f }, { "reverb.decay", 0.7f }, { "reverb.mix", 1.2f } } },
        { "Kick", "Deep body, clear beater, tight tail", 2500, 20, 160,
          { { "voice.tune", 58.0f }, { "voice.body", 6.8f }, { "voice.attack", 6.8f }, { "voice.sustain", 4.0f }, { "voice.tone", 6.4f }, { "gate.on", 1.0f }, { "gate.threshold", -28.0f }, { "gate.hold", 80.0f }, { "gate.release", 160.0f },
            { "comp.on", 1.0f }, { "comp.squash", 3.5f }, { "comp.attack", 20.0f }, { "comp.level", 3.3f }, { "layer.type", 0.0f }, { "layer.decay", 350.0f } } },
        { "Snare", "Crack on top, body below, short plate", 3500, 150, 9000,
          { { "voice.tune", 200.0f }, { "voice.body", 6.2f }, { "voice.attack", 6.6f }, { "voice.sustain", 5.5f }, { "voice.tone", 6.2f }, { "gate.on", 1.0f }, { "gate.threshold", -26.0f }, { "gate.hold", 90.0f }, { "gate.release", 200.0f },
            { "comp.on", 1.0f }, { "comp.squash", 4.0f }, { "comp.attack", 10.0f }, { "comp.level", 4.0f }, { "drive.on", 1.0f }, { "drive.type", 1.0f }, { "drive.gain", 4.0f }, { "drive.mix", 6.0f },
            { "layer.type", 2.0f }, { "layer.decay", 220.0f }, { "reverb.on", 1.0f }, { "reverb.type", 2.0f }, { "reverb.decay", 0.9f }, { "reverb.mix", 1.3f } } },
        { "Toms", "Round and big, with a gated room", 3000, 60, 700,
          { { "voice.tune", 105.0f }, { "voice.body", 6.6f }, { "voice.attack", 6.4f }, { "voice.sustain", 5.8f }, { "voice.tone", 5.8f }, { "voice.width", 6.0f }, { "gate.on", 1.0f }, { "gate.threshold", -28.0f }, { "gate.hold", 180.0f }, { "gate.release", 350.0f },
            { "comp.on", 1.0f }, { "comp.squash", 3.0f }, { "comp.level", 3.7f }, { "layer.type", 5.0f }, { "reverb.on", 1.0f }, { "reverb.type", 4.0f }, { "reverb.decay", 1.6f }, { "reverb.hold", 260.0f }, { "reverb.mix", 2.0f } } },
        { "Hats & Cymbals", "Silky top, soft stick, wide picture", 7000, 3000, 20000,
          { { "voice.tune", 450.0f }, { "voice.body", 4.0f }, { "voice.attack", 4.3f }, { "voice.tone", 6.2f }, { "voice.width", 6.5f }, { "drive.on", 1.0f }, { "drive.type", 0.0f }, { "drive.gain", 3.0f }, { "drive.level", 5.7f },
            { "mod.type", 1.0f }, { "mod.rate", 0.15f }, { "mod.depth", 5.0f }, { "mod.mix", 3.0f } } },
        { "Percussion", "Lively hands with dub echoes", 4500, 150, 14000,
          { { "voice.tune", 260.0f }, { "voice.body", 5.6f }, { "voice.attack", 6.2f }, { "voice.width", 6.5f }, { "comp.on", 1.0f }, { "comp.squash", 3.0f }, { "comp.mix", 7.0f }, { "comp.level", 4.2f },
            { "delay.on", 1.0f }, { "delay.sync", 2.0f }, { "delay.mode", 1.0f }, { "delay.feedback", 3.0f }, { "delay.mix", 1.2f }, { "reverb.on", 1.0f }, { "reverb.type", 1.0f }, { "reverb.decay", 0.9f }, { "reverb.mix", 1.4f } } },
        { "Drum Machine", "Warm converter, solid low end", 6000, 20, 20000,
          { { "voice.tune", 55.0f }, { "voice.body", 6.2f }, { "voice.attack", 5.6f }, { "comp.on", 1.0f }, { "comp.squash", 3.5f }, { "comp.release", 90.0f }, { "drive.on", 1.0f }, { "drive.type", 2.0f }, { "drive.gain", 3.0f }, { "drive.mix", 6.0f },
            { "lofi.on", 1.0f }, { "lofi.bits", 12.0f }, { "lofi.rate", 26000.0f }, { "lofi.mix", 6.0f }, { "layer.type", 4.0f }, { "layer.decay", 900.0f }, { "layer.focus", 1.0f } } },
        { "Hybrid Rock Kit", "Smashed kit with a synthetic sub kick", 4500, 20, 20000,
          { { "voice.tune", 65.0f }, { "voice.body", 6.0f }, { "voice.attack", 7.0f }, { "voice.sustain", 5.8f }, { "voice.tone", 6.4f }, { "comp.on", 1.0f }, { "comp.squash", 6.5f }, { "comp.attack", 8.0f }, { "comp.release", 80.0f }, { "comp.mix", 6.0f }, { "comp.level", 4.6f },
            { "drive.on", 1.0f }, { "drive.type", 2.0f }, { "drive.gain", 5.0f }, { "drive.mix", 5.0f }, { "layer.on", 1.0f }, { "layer.type", 0.0f }, { "layer.focus", 1.0f }, { "layer.decay", 380.0f }, { "layer.level", 4.0f },
            { "reverb.on", 1.0f }, { "reverb.type", 4.0f }, { "reverb.decay", 1.4f }, { "reverb.hold", 160.0f }, { "reverb.mix", 1.3f } } },
    } };
    return models;
}

const std::array<pedals::DriveModel, kNumDrumDrives>& drumDriveModels() noexcept {
    static const std::array<pedals::DriveModel, kNumDrumDrives> models = { {
        //                  inLow bass gmin gmax  k+    k-   clean rect g2   k2+   k2-   bell  dB   dark    bright  trim   hold
        { "Tape Warmth",    20e3,  10,  0,   22, 1.40, 1.40, 0.0, 0.0, 0,  0.0,  0.0,    95, 1.5, 3500, 22000, -9.5, 0.65 },
        { "Tube Punch",     20e3,  14,  3,   30, 1.10, 0.60, 0.3, 0.0, 0,  0.0,  0.0,   180, 2.0, 3000, 20000, -11.5, 0.5 },
        { "Console Crunch", 20e3,  25,  5,   36, 0.80, 0.80, 0.0, 0.0, 5,  0.90, 0.70, 2800, 2.0, 2500, 18000, -11.5, 0.25 },
        { "Blown Speaker",  20e3,  70,  4,   42, 0.45, 0.40, 0.0, 0.0, 8,  0.45, 0.45, 1300, 6.0, 1200,  7000, -8.0, 0.12 },
    } };
    return models;
}

// --- Gate -------------------------------------------------------------------
void DrumGate::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    mix_.prepare(sr_, 0.020);
    envDown_ = rate(0.012, sr_);
    openRate_ = rate(0.00015, sr_);
}

void DrumGate::reset(bool on) noexcept {
    mix_.setImmediate(on ? 1.0f : 0.0f);
    env_ = 0.0; gain_ = 1.0; hold_ = 0; open_ = false;
    key_ = {};
}

void DrumGate::process(double* const* ch, int nch, int n, bool on, int drum, const Settings& s) noexcept {
    mix_.setTarget(on ? 1.0f : 0.0f);
    const auto& m = drums()[static_cast<size_t>(drum)];
    const double hp = lowpass(m.keyLowHz, sr_), lp = lowpass(m.keyHighHz, sr_);
    const double openAt = dbToGain(s.thresholdDb), closeAt = 0.5 * openAt, floor = dbToGain(-s.rangeDb);
    const double fall = std::pow(10.0, -3.0 / (std::max(1.0, s.releaseMs) * 0.001 * sr_)); // 60 dB per release time
    for (int i = 0; i < n; ++i) {
        double level = 0.0;
        for (int c = 0; c < nch; ++c) {
            auto& z = key_[static_cast<size_t>(c)];
            double v = ch[c][i];
            z[0] += hp * (v - z[0]); v -= z[0];
            z[1] += hp * (v - z[1]); v -= z[1];
            z[2] += lp * (v - z[2]);
            z[3] += lp * (z[2] - z[3]);
            level = std::max(level, std::fabs(z[3]));
        }
        env_ = level > env_ ? level : env_ + envDown_ * (level - env_);
        if (env_ >= openAt) { open_ = true; hold_ = static_cast<int>(s.holdMs * 0.001 * sr_); }
        else if (env_ < closeAt && hold_ > 0) --hold_;
        if (hold_ == 0) open_ = false;
        gain_ = open_ ? gain_ + openRate_ * (1.0 - gain_) : std::max(floor, gain_ * fall);
        const double mix = smooth(mix_.next());
        if (mix > 0.0) for (int c = 0; c < nch; ++c) ch[c][i] += mix * (gain_ - 1.0) * ch[c][i];
    }
}

// --- Voice --------------------------------------------------------------------
void DrumVoice::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    for (auto* s : { &body_, &tone_, &attack_, &sustain_, &width_ }) s->prepare(sr_, 0.030);
    tuneHz_.prepare(sr_, 0.050); toneHz_.prepare(sr_, 0.050);
    fastUp_ = rate(0.0004, sr_); fastDown_ = rate(0.025, sr_);
    slowUp_ = rate(0.020, sr_); slowDown_ = rate(0.070, sr_);
    tailUp_ = rate(0.0003, sr_); shortDown_ = rate(0.035, sr_); longDown_ = rate(0.300, sr_);
    liftRate_ = rate(0.0008, sr_); hangRate_ = rate(0.006, sr_); dropRate_ = rate(0.0004, sr_);
}

void DrumVoice::reset() noexcept {
    band_ = {}; shelf_ = {};
    fast_ = slow_ = shortTail_ = longTail_ = lift_ = hang_ = 0.0;
    snap_ = true;
}

void DrumVoice::process(double* const* ch, int nch, int n, int drum, const Knobs& k) noexcept {
    const auto turn = [](double knob) { return knob * 0.2 - 1.0; };
    body_.setTarget(static_cast<float>(dbToGain(12.0 * turn(k.body)) - 1.0));
    tone_.setTarget(static_cast<float>(dbToGain(9.0 * turn(k.tone)) - 1.0));
    attack_.setTarget(static_cast<float>(12.0 * turn(k.attack)));
    sustain_.setTarget(static_cast<float>(12.0 * turn(k.sustain)));
    width_.setTarget(static_cast<float>(turn(k.width)));
    tuneHz_.setTarget(static_cast<float>(k.tuneHz));
    toneHz_.setTarget(static_cast<float>(drums()[static_cast<size_t>(drum)].toneHz));
    if (snap_) {
        for (auto* s : { &body_, &tone_, &attack_, &sustain_, &width_ }) s->setImmediate(s->target());
        tuneHz_.setImmediate(static_cast<float>(k.tuneHz));
        toneHz_.setImmediate(static_cast<float>(drums()[static_cast<size_t>(drum)].toneHz));
    }
    const double gTo = std::tan(kPi * std::min(0.4 * sr_, static_cast<double>(tuneHz_.skip(n))) / sr_), shelfTo = lowpass(toneHz_.skip(n), sr_);
    if (snap_) { g_ = gTo; shelfA_ = shelfTo; snap_ = false; }
    const double gStep = (gTo - g_) / n, shelfStep = (shelfTo - shelfA_) / n;
    constexpr double kDamp = 1.0; // 1/Q: about one and a half octaves
    for (int i = 0; i < n; ++i) {
        g_ += gStep; shelfA_ += shelfStep;
        const double body = body_.next(), tone = tone_.next(), attackDb = attack_.next(), sustainDb = sustain_.next(), w = width_.next();
        const double a1 = 1.0 / (1.0 + g_ * (g_ + kDamp));
        double level = 0.0;
        for (int c = 0; c < nch; ++c) {
            const auto s = static_cast<size_t>(c);
            const double x = ch[c][i];
            auto& z = band_[s]; // state-variable filter: stays stable while Tune moves
            const double v1 = a1 * (z[0] + g_ * (x - z[1])), v2 = z[1] + g_ * v1;
            z[0] = 2.0 * v1 - z[0]; z[1] = 2.0 * v2 - z[1];
            shelf_[s] += shelfA_ * (x - shelf_[s]);
            level = std::max(level, std::fabs(x));
            ch[c][i] = x + body * kDamp * v1 + tone * (x - shelf_[s]);
        }
        // An onset is where a quick level reading runs ahead of a slow one, a tail where a short
        // memory of the peak falls behind a long one. Both sides share the readings.
        fast_ += (level > fast_ ? fastUp_ : fastDown_) * (level - fast_);
        slow_ += (level > slow_ ? slowUp_ : slowDown_) * (level - slow_);
        shortTail_ += (level > shortTail_ ? tailUp_ : shortDown_) * (level - shortTail_);
        longTail_ += (level > longTail_ ? tailUp_ : longDown_) * (level - longTail_);
        constexpr double kFloor = 1e-3;
        lift_ += liftRate_ * (std::clamp((fast_ + kFloor) / (slow_ + kFloor) - 1.6, 0.0, 2.0) * 0.5 - lift_);
        const double hang = std::clamp((longTail_ + kFloor) / (shortTail_ + kFloor) - 1.5, 0.0, 2.5) * 0.4;
        hang_ += (hang > hang_ ? hangRate_ : dropRate_) * (hang - hang_); // out of the way when the next hit arrives
        const double shapeDb = attackDb * lift_ + sustainDb * hang_;
        if (shapeDb > 0.0 || shapeDb < 0.0) { const double g = dbToGain(shapeDb); for (int c = 0; c < nch; ++c) ch[c][i] *= g; }
        if (nch > 1) {
            const double side = 0.5 * (ch[0][i] - ch[1][i]);
            ch[0][i] += w * side;
            ch[1][i] -= w * side;
        }
    }
    g_ = gTo; shelfA_ = shelfTo;
}

// --- Bus compressor -----------------------------------------------------------
void BusCompressor::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    active_.prepare(sr_, 0.020);
    for (auto* s : { &squash_, &mix_, &level_ }) s->prepare(sr_, 0.030);
    peakDown_ = rate(0.012, sr_);
    keyA_ = lowpass(45.0, sr_);
}

void BusCompressor::reset(bool on) noexcept {
    active_.setImmediate(on ? 1.0f : 0.0f);
    peak_ = reduction_ = 0.0;
    keyLow_ = {};
    snap_ = true;
}

void BusCompressor::process(double* const* ch, int nch, int n, bool on, const Settings& s) noexcept {
    active_.setTarget(on ? 1.0f : 0.0f);
    squash_.setTarget(static_cast<float>(s.squash));
    mix_.setTarget(static_cast<float>(s.mix));
    level_.setTarget(static_cast<float>(dbToGain((s.level - 5.0) * 3.0)));
    if (snap_) { for (auto* p : { &squash_, &mix_, &level_ }) p->setImmediate(p->target()); snap_ = false; }
    const double attack = rate(s.attackMs * 0.001, sr_), release = rate(s.releaseMs * 0.001, sr_);
    constexpr double kSlope = 1.0 - 1.0 / 6.0, kKnee = 8.0;
    for (int i = 0; i < n; ++i) {
        double level = 0.0;
        for (int c = 0; c < nch; ++c) { // rumble below the drums does not pump
            auto& z = keyLow_[static_cast<size_t>(c)];
            z += keyA_ * (ch[c][i] - z);
            level = std::max(level, std::fabs(ch[c][i] - z));
        }
        peak_ = level > peak_ ? level : peak_ + peakDown_ * (level - peak_);
        const double threshold = -6.0 - 3.0 * squash_.next();
        const double over = 20.0 * std::log10(peak_ + 1e-7) - threshold;
        const double want = kSlope * (over <= -0.5 * kKnee ? 0.0 : over >= 0.5 * kKnee ? over : (over + 0.5 * kKnee) * (over + 0.5 * kKnee) / (2.0 * kKnee));
        reduction_ += (want > reduction_ ? attack : release) * (want - reduction_);
        const double makeup = 0.42 * (-6.0 - threshold);
        const double blend = mix_.next(), level2 = level_.next(), act = smooth(active_.next());
        const double g = act > 0.0 ? 1.0 + act * ((1.0 + blend * (dbToGain(makeup - reduction_) - 1.0)) * level2 - 1.0) : 1.0;
        for (int c = 0; c < nch; ++c) ch[c][i] *= g;
    }
}

} // namespace nightrig::drumfx
