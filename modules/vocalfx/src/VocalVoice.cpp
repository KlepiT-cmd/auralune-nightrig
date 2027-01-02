#include "nightrig/vocalfx/VocalVoice.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::vocalfx {

static double rate(double seconds, double fs) noexcept { return 1.0 - std::exp(-1.0 / (seconds * fs)); }
static double lowpass(double hz, double fs) noexcept { return 1.0 - std::exp(-kTwoPi * std::min(hz, 0.45 * fs) / fs); }
static double warp(double hz, double fs) noexcept { return std::tan(kPi * std::min(hz, 0.45 * fs) / fs); }
static double smooth(double t) noexcept { return t * t * (3.0 - 2.0 * t); }

const std::array<VoiceModel, kNumVoices>& voices() noexcept {
    // reverb.type: 0 Spring, 1 Room, 2 Plate, 3 Hall. delay.sync: 0 Free, 1 1/4, 2 1/8 dotted, 3 1/8, 4 1/8T, 5 1/16
    static const std::array<VoiceModel, kNumVoices> models = { {
        { "Lead Vocal", "Clear and close, with a plate behind it", 190, 950, 3600, 9500,
          { { "clean.on", 1.0f }, { "clean.lowcut", 90.0f }, { "clean.deess", 5.0f }, { "clean.depop", 5.0f }, { "clean.breath", 3.0f }, { "voice.nose", 4.2f }, { "voice.presence", 6.2f }, { "voice.air", 6.6f },
            { "comp.on", 1.0f }, { "comp.squash", 4.5f }, { "delay.on", 1.0f }, { "delay.sync", 1.0f }, { "delay.feedback", 2.0f }, { "delay.mix", 0.8f }, { "delay.duck", 7.0f },
            { "reverb.on", 1.0f }, { "reverb.type", 2.0f }, { "reverb.decay", 1.6f }, { "reverb.mix", 1.4f }, { "reverb.duck", 4.0f } } },
        { "Soft & Airy", "Whisper-close top and a long hall", 220, 800, 4200, 9000,
          { { "clean.on", 1.0f }, { "clean.lowcut", 100.0f }, { "clean.deess", 6.0f }, { "clean.depop", 6.0f }, { "voice.chest", 4.6f }, { "voice.nose", 4.0f }, { "voice.presence", 5.8f }, { "voice.air", 8.0f },
            { "comp.on", 1.0f }, { "comp.squash", 5.5f }, { "comp.speed", 4.0f }, { "double.on", 1.0f }, { "double.type", 1.0f }, { "double.level", 2.5f },
            { "reverb.on", 1.0f }, { "reverb.type", 3.0f }, { "reverb.decay", 3.2f }, { "reverb.mix", 2.4f }, { "reverb.duck", 5.0f } } },
        { "Rock Vocal", "Gritty, forward, doubled", 200, 900, 3000, 8000,
          { { "clean.on", 1.0f }, { "clean.lowcut", 110.0f }, { "clean.deess", 4.0f }, { "clean.depop", 5.0f }, { "voice.chest", 5.6f }, { "voice.nose", 4.4f }, { "voice.presence", 6.8f }, { "voice.air", 5.8f },
            { "comp.on", 1.0f }, { "comp.squash", 6.5f }, { "comp.speed", 6.5f }, { "drive.on", 1.0f }, { "drive.type", 1.0f }, { "drive.gain", 4.0f }, { "drive.mix", 5.0f },
            { "double.on", 1.0f }, { "double.level", 3.0f }, { "delay.on", 1.0f }, { "delay.time", 110.0f }, { "delay.feedback", 1.0f }, { "delay.mix", 1.0f }, { "reverb.on", 1.0f }, { "reverb.type", 1.0f }, { "reverb.decay", 0.9f }, { "reverb.mix", 1.2f } } },
        { "Rap", "Dry, dense, right in front", 160, 700, 3200, 9000,
          { { "clean.on", 1.0f }, { "clean.lowcut", 80.0f }, { "clean.deess", 5.5f }, { "clean.depop", 7.0f }, { "clean.breath", 6.0f }, { "voice.chest", 5.8f }, { "voice.nose", 4.0f }, { "voice.presence", 6.6f }, { "voice.air", 6.0f },
            { "comp.on", 1.0f }, { "comp.squash", 6.5f }, { "comp.speed", 8.0f }, { "drive.on", 1.0f }, { "drive.type", 0.0f }, { "drive.gain", 4.0f }, { "drive.mix", 6.0f }, { "delay.sync", 1.0f }, { "delay.duck", 8.0f },
            { "double.type", 0.0f }, { "reverb.on", 1.0f }, { "reverb.type", 1.0f }, { "reverb.decay", 0.4f }, { "reverb.mix", 0.7f } } },
        { "Scream", "Tamed harshness, thick and aggressive", 240, 1200, 2600, 7000,
          { { "clean.on", 1.0f }, { "clean.lowcut", 130.0f }, { "clean.deess", 4.0f }, { "clean.depop", 6.0f }, { "clean.breath", 4.0f }, { "voice.chest", 6.4f }, { "voice.nose", 5.4f }, { "voice.presence", 5.8f }, { "voice.air", 4.6f },
            { "comp.on", 1.0f }, { "comp.squash", 7.5f }, { "comp.speed", 7.5f }, { "drive.on", 1.0f }, { "drive.type", 3.0f }, { "drive.gain", 5.0f }, { "drive.mix", 5.0f },
            { "double.on", 1.0f }, { "double.type", 1.0f }, { "double.loose", 6.0f }, { "double.level", 4.0f }, { "reverb.on", 1.0f }, { "reverb.type", 1.0f }, { "reverb.decay", 1.1f }, { "reverb.mix", 1.2f } } },
        { "Backing Vocals", "Wide stack that sits behind the lead", 230, 1000, 3000, 10000,
          { { "clean.on", 1.0f }, { "clean.lowcut", 150.0f }, { "clean.deess", 7.0f }, { "clean.depop", 5.0f }, { "clean.breath", 7.0f }, { "voice.chest", 3.8f }, { "voice.presence", 4.6f }, { "voice.air", 7.0f }, { "voice.width", 6.0f },
            { "comp.on", 1.0f }, { "comp.squash", 6.0f }, { "comp.level", 4.2f }, { "harmony.on", 1.0f }, { "harmony.type", 5.0f }, { "harmony.level", 4.5f }, { "double.on", 1.0f }, { "double.type", 2.0f }, { "double.level", 5.0f },
            { "reverb.on", 1.0f }, { "reverb.type", 3.0f }, { "reverb.decay", 2.2f }, { "reverb.mix", 2.0f } } },
        { "Spoken Voice", "Podcast and narration: warm, even, clean", 130, 500, 3400, 9000,
          { { "clean.on", 1.0f }, { "clean.lowcut", 70.0f }, { "clean.deess", 6.0f }, { "clean.depop", 8.0f }, { "clean.breath", 6.0f }, { "clean.gate", -50.0f }, { "voice.chest", 6.2f }, { "voice.nose", 4.0f }, { "voice.presence", 6.0f }, { "voice.air", 5.6f },
            { "comp.on", 1.0f }, { "comp.squash", 5.5f }, { "comp.speed", 4.0f } } },
        { "Electronic Voice", "Hard-tuned and synthetic", 200, 900, 4000, 10000,
          { { "clean.on", 1.0f }, { "clean.lowcut", 110.0f }, { "clean.deess", 5.0f }, { "clean.depop", 5.0f }, { "clean.breath", 5.0f }, { "voice.nose", 4.0f }, { "voice.presence", 6.4f }, { "voice.air", 7.2f },
            { "tune.on", 1.0f }, { "tune.amount", 10.0f }, { "tune.speed", 10.0f }, { "comp.on", 1.0f }, { "comp.squash", 6.0f }, { "robot.on", 1.0f }, { "robot.type", 0.0f }, { "robot.mix", 3.0f },
            { "double.on", 1.0f }, { "double.type", 1.0f }, { "double.level", 3.0f }, { "delay.on", 1.0f }, { "delay.sync", 2.0f }, { "delay.mode", 1.0f }, { "delay.feedback", 3.5f }, { "delay.mix", 1.2f }, { "delay.duck", 6.0f },
            { "reverb.on", 1.0f }, { "reverb.type", 2.0f }, { "reverb.decay", 2.0f }, { "reverb.mix", 1.5f } } },
    } };
    return models;
}

const std::array<pedals::DriveModel, kNumVocalDrives>& vocalDriveModels() noexcept {
    static const std::array<pedals::DriveModel, kNumVocalDrives> models = { {
        //                  inLow bass gmin gmax  k+    k-   clean rect g2   k2+   k2-   bell  dB   dark    bright  trim   hold
        { "Preamp Warmth",  20e3,  20,  0,   24, 1.30, 0.90, 0.2, 0.0, 0,  0.0,  0.0,   220, 1.0, 4000, 22000, -10.0, 0.6 },
        { "Tube Shout",     20e3,  90,  6,   34, 0.90, 0.55, 0.3, 0.0, 0,  0.0,  0.0,  2200, 2.5, 3000, 16000, -11.0, 0.45 },
        { "Torn Preamp",    20e3, 140,  8,   42, 0.60, 0.60, 0.0, 0.0, 6,  0.70, 0.40, 1500, 3.0, 2500, 12000, -10.0, 0.25 },
        { "Scream Fuzz",    20e3, 180, 10,   48, 0.35, 0.25, 0.0, 0.0, 9,  0.40, 0.40,  900, 4.0, 1800,  9000, -7.5, 0.12 },
    } };
    return models;
}

// --- Clean-up -----------------------------------------------------------------
void CleanUp::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    mix_.prepare(sr_, 0.030);
    cutHz_.prepare(sr_, 0.050);
    for (auto* a : { &essAmount_, &popAmount_ }) a->prepare(sr_, 0.030);
}

void CleanUp::reset(bool on) noexcept {
    mix_.setImmediate(on ? 1.0f : 0.0f);
    side_ = {};
    sibilance_ = body_ = ess_ = thump_ = rest_ = pop_ = level_ = loud_ = breathDb_ = gateDb_ = essDb_ = 0.0;
    unvoiced_ = hold_ = 0;
    snap_ = open_ = true;
}

void CleanUp::process(double* const* ch, int nch, int n, bool on, bool voiced, const Settings& s) noexcept {
    mix_.setTarget(on ? 1.0f : 0.0f);
    cutHz_.setTarget(static_cast<float>(s.lowCutHz));
    essAmount_.setTarget(static_cast<float>(0.94 * s.deEss)); popAmount_.setTarget(static_cast<float>(s.dePop * (2.0 - s.dePop)));
    if (snap_) { cutHz_.setImmediate(static_cast<float>(s.lowCutHz)); for (auto* a : { &essAmount_, &popAmount_ }) a->setImmediate(a->target()); }
    const double cutTo = warp(static_cast<double>(cutHz_.skip(n)), sr_);
    if (snap_) { cut_ = cutTo; snap_ = false; }
    const double cutStep = (cutTo - cut_) / n;
    const double high = warp(5200.0, sr_), low = lowpass(120.0, sr_), thin = warp(140.0, sr_);
    const double quick = rate(0.0015, sr_), fall = rate(0.030, sr_), slow = rate(0.060, sr_), forget = rate(4.0, sr_), glide = rate(0.025, sr_), back = rate(0.120, sr_);
    constexpr double kDamp = 1.41421356;
    const double highNorm = 1.0 / (1.0 + high * (high + kDamp));
    const double thinNorm = 1.0 / (1.0 + thin * (thin + kDamp));
    const double openAt = dbToGain(s.gateDb);
    const bool gated = s.gateDb > -79.5;
    unvoiced_ = voiced ? 0 : std::min(unvoiced_ + n, static_cast<int>(sr_)); // a second is as good as forever
    for (int i = 0; i < n; ++i) {
        cut_ += cutStep;
        const double cutNorm = 1.0 / (1.0 + cut_ * (cut_ + kDamp));
        double clean[2] = {}, top[2] = {}, lean[2] = {}, hiss = 0.0, full = 0.0, rumble = 0.0, upper = 0.0;
        for (int c = 0; c < nch; ++c) {
            auto& z = side_[static_cast<size_t>(c)];
            const double x = ch[c][i];
            const double v = (x - z.c2 - (cut_ + kDamp) * z.c1) * cutNorm, b = cut_ * v + z.c1, l = cut_ * b + z.c2; // low cut
            z.c1 = cut_ * v + b; z.c2 = cut_ * b + l;
            const double w = (v - z.h2 - (high + kDamp) * z.h1) * highNorm, hb = high * w + z.h1, hl = high * hb + z.h2; // sibilants
            z.h1 = high * w + hb; z.h2 = high * hb + hl;
            z.p1 += low * (v - z.p1); z.p2 += low * (z.p1 - z.p2); // pops
            const double q = (v - z.q2 - (thin + kDamp) * z.q1) * thinNorm, qb = thin * q + z.q1, ql = thin * qb + z.q2; // the voice without its low end
            z.q1 = thin * q + qb; z.q2 = thin * qb + ql;
            clean[c] = v; top[c] = v - hl; lean[c] = q;
            hiss = std::max(hiss, std::fabs(w)); full = std::max(full, std::fabs(v));
            rumble = std::max(rumble, std::fabs(z.p2)); upper = std::max(upper, std::fabs(q));
        }
        sibilance_ += (hiss > sibilance_ ? quick : fall) * (hiss - sibilance_);
        body_ += (full > body_ ? quick : fall) * (full - body_);
        thump_ += (rumble > thump_ ? quick : slow) * (rumble - thump_);
        rest_ += (upper > rest_ ? quick : slow) * (upper - rest_);
        level_ += (full > level_ ? quick : slow) * (full - level_);
        loud_ += (level_ > loud_ ? fall : forget) * (level_ - loud_);
        // A sibilant is where the top holds most of the level, whatever the level is.
        const double wantEss = std::clamp((sibilance_ / (body_ + 1e-5) - 0.32) / 0.25, 0.0, 1.0);
        ess_ += (wantEss > ess_ ? quick : fall) * (wantEss - ess_);
        const double wantPop = std::clamp((thump_ / (rest_ + 1e-4) - 0.8) / 0.5, 0.0, 1.0);
        pop_ += (wantPop > pop_ ? quick : slow) * (wantPop - pop_);
        // A breath has no pitch for a while and lies well below the singing.
        const bool breath = unvoiced_ > 0.045 * sr_ && level_ < (ess_ < 0.5 ? 0.22 : 0.16) * loud_; // a soft s is no breath
        breathDb_ += (breath ? glide : 4.0 * glide) * ((breath ? -24.0 * s.breath : 0.0) - breathDb_);
        if (!gated || level_ >= openAt) { open_ = true; hold_ = static_cast<int>(0.120 * sr_); }
        else if (level_ < 0.6 * openAt && hold_ > 0) --hold_;
        if (hold_ == 0) open_ = false;
        gateDb_ += (open_ ? quick : back) * ((open_ ? 0.0 : -50.0) - gateDb_);
        const double t = mix_.next(), essCut = static_cast<double>(essAmount_.next()) * ess_, popCut = static_cast<double>(popAmount_.next()) * pop_;
        if (t <= 0.0) continue;
        const double wet = smooth(t), gain = dbToGain(breathDb_ + gateDb_);
        for (int c = 0; c < nch; ++c) {
            const double y = gain * (clean[c] - essCut * top[c] - popCut * (clean[c] - lean[c]));
            ch[c][i] += wet * (y - ch[c][i]);
        }
    }
    cut_ = cutTo;
    essDb_ = on ? -20.0 * std::log10(1.0 - static_cast<double>(essAmount_.current()) * ess_) : 0.0;
}

// --- Tone ---------------------------------------------------------------------
void VoiceTone::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    for (auto& a : amount_) a.prepare(sr_, 0.030);
    for (auto& h : hz_) h.prepare(sr_, 0.050);
}

void VoiceTone::reset() noexcept { band_ = {}; shelf_ = {}; snap_ = true; }

void VoiceTone::process(double* const* ch, int nch, int n, int voice, const Knobs& k) noexcept {
    const auto& m = voices()[static_cast<size_t>(voice)];
    const std::array<double, 4> centre = { m.chestHz, m.noseHz, m.presenceHz, m.airHz };
    for (size_t b = 0; b < 4; ++b) {
        amount_[b].setTarget(static_cast<float>(dbToGain(10.0 * (k[b] * 0.2 - 1.0)) - 1.0));
        hz_[b].setTarget(static_cast<float>(centre[b]));
    }
    amount_[4].setTarget(static_cast<float>(k[4] * 0.2 - 1.0));
    if (snap_) {
        for (auto& a : amount_) a.setImmediate(a.target());
        for (size_t b = 0; b < 4; ++b) hz_[b].setImmediate(static_cast<float>(centre[b]));
    }
    std::array<double, 4> to{}, step{};
    for (size_t b = 0; b < 4; ++b) {
        const auto hz = static_cast<double>(hz_[b].skip(n));
        to[b] = b < 3 ? warp(hz, sr_) : lowpass(hz, sr_);
        if (snap_) g_[b] = to[b];
        step[b] = (to[b] - g_[b]) / n;
    }
    snap_ = false;
    constexpr std::array<double, 3> kDamp = { 1.1, 1.0, 1.2 }; // 1/Q
    for (int i = 0; i < n; ++i) {
        std::array<double, 5> a;
        for (size_t b = 0; b < 5; ++b) a[b] = static_cast<double>(amount_[b].next());
        for (size_t b = 0; b < 4; ++b) g_[b] += step[b];
        for (int c = 0; c < nch; ++c) {
            const auto side = static_cast<size_t>(c);
            double x = ch[c][i];
            for (size_t b = 0; b < 3; ++b) {
                auto& z = band_[side][b];
                const double a1 = 1.0 / (1.0 + g_[b] * (g_[b] + kDamp[b]));
                const double v1 = a1 * (z[0] + g_[b] * (x - z[1])), v2 = z[1] + g_[b] * v1;
                z[0] = 2.0 * v1 - z[0]; z[1] = 2.0 * v2 - z[1];
                x += a[b] * kDamp[b] * v1;
            }
            shelf_[side] += g_[3] * (x - shelf_[side]);
            ch[c][i] = x + a[3] * (x - shelf_[side]);
        }
        if (nch > 1) {
            const double half = 0.5 * (ch[0][i] - ch[1][i]);
            ch[0][i] += a[4] * half;
            ch[1][i] -= a[4] * half;
        }
    }
    g_ = to;
}

// --- Leveller -------------------------------------------------------------------
void Leveller::prepare(double sampleRate) noexcept {
    sr_ = sampleRate;
    active_.prepare(sr_, 0.020);
    for (auto* s : { &squash_, &mix_, &level_ }) s->prepare(sr_, 0.030);
    keyA_ = lowpass(80.0, sr_);
}

void Leveller::reset(bool on) noexcept {
    active_.setImmediate(on ? 1.0f : 0.0f);
    power_ = peak_ = slow_ = fast_ = 0.0;
    keyLow_ = {};
    snap_ = true;
}

void Leveller::process(double* const* ch, int nch, int n, bool on, const Settings& s, double* gain) noexcept {
    active_.setTarget(on ? 1.0f : 0.0f);
    squash_.setTarget(static_cast<float>(s.squash));
    mix_.setTarget(static_cast<float>(s.mix));
    level_.setTarget(static_cast<float>(dbToGain((s.level - 5.0) * 3.0)));
    if (snap_) { for (auto* p : { &squash_, &mix_, &level_ }) p->setImmediate(p->target()); snap_ = false; }
    const double hurry = std::exp2((5.0 - s.speed) * 0.4); // 4 times slower ... 4 times faster
    const double average = rate(0.030, sr_), slowUp = rate(0.040 * hurry, sr_), slowDown = rate(0.500 * hurry, sr_);
    const double fastUp = rate(0.0015, sr_), fastDown = rate(0.080 * hurry, sr_), peakDown = rate(0.010, sr_);
    const auto over = [](double db, double knee) { return db <= -0.5 * knee ? 0.0 : db >= 0.5 * knee ? db : (db + 0.5 * knee) * (db + 0.5 * knee) / (2.0 * knee); };
    for (int i = 0; i < n; ++i) {
        double level = 0.0;
        for (int c = 0; c < nch; ++c) {
            auto& z = keyLow_[static_cast<size_t>(c)];
            z += keyA_ * (ch[c][i] - z);
            level = std::max(level, std::fabs(ch[c][i] - z));
        }
        power_ += average * (level * level - power_);
        peak_ = level > peak_ ? level : peak_ + peakDown * (level - peak_);
        const double threshold = -18.0 - 2.6 * static_cast<double>(squash_.next()); // of the average level
        const double wantSlow = 0.70 * over(10.0 * std::log10(power_ + 1e-12) - threshold, 10.0);
        slow_ += (wantSlow > slow_ ? slowUp : slowDown) * (wantSlow - slow_);
        const double wantFast = 0.80 * over(20.0 * std::log10(peak_ + 1e-7) - slow_ - (threshold + 9.0), 6.0);
        fast_ += (wantFast > fast_ ? fastUp : fastDown) * (wantFast - fast_);
        const double makeup = 0.70 * (-18.0 - threshold);
        const double blend = static_cast<double>(mix_.next()), out = static_cast<double>(level_.next()), act = smooth(static_cast<double>(active_.next()));
        const double g = act > 0.0 ? 1.0 + act * ((1.0 + blend * (dbToGain(makeup - slow_ - fast_) - 1.0)) * out - 1.0) : 1.0;
        for (int c = 0; c < nch; ++c) ch[c][i] *= g;
        gain[i] = g;
    }
}

} // namespace nightrig::vocalfx
