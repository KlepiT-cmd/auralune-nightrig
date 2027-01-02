#include "nightrig/keysfx/KeyVoice.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::keysfx {

static double rate(double seconds, double fs) noexcept { return 1.0 - std::exp(-1.0 / (seconds * fs)); }
static double lowpass(double hz, double fs) noexcept { return 1.0 - std::exp(-kTwoPi * std::min(hz, 0.45 * fs) / fs); }

const std::array<KeyboardModel, kNumKeyboards>& keyboards() noexcept {
    static const std::array<KeyboardModel, kNumKeyboards> models = { {
        { "Grand Piano", "Open lid, ringing strings, concert hall",
          { "Body", "Hammer", "Lid", "Strings", "Width" }, 170, 7, 1800, 10, 3200, 7, 65.406, 3.2, 3800, 1.0,
          { { "voice.strings", 3.0f }, { "voice.tone", 5.5f }, { "reverb.on", 1.0f }, { "reverb.type", 3.0f }, { "reverb.decay", 2.2f }, { "reverb.mix", 1.6f } } },
        { "Upright Piano", "Soft felt hammers in a small room",
          { "Body", "Hammer", "Air", "Strings", "Width" }, 240, 7, 1200, 12, 2400, 9, 65.406, 2.0, 2400, 0.9,
          { { "voice.body", 6.0f }, { "voice.attack", 2.5f }, { "voice.tone", 3.5f }, { "voice.strings", 2.5f }, { "voice.width", 4.0f },
            { "comp.on", 1.0f }, { "comp.sustain", 2.5f }, { "reverb.on", 1.0f }, { "reverb.type", 1.0f }, { "reverb.decay", 0.9f }, { "reverb.mix", 2.0f } } },
        { "Tine Electric Piano", "Bell tones swinging from side to side",
          { "Body", "Tine", "Bell", "Ring", "Width" }, 220, 7, 2200, 10, 1800, 8, 130.813, 1.2, 5000, 0.7,
          { { "voice.tone", 6.0f }, { "voice.attack", 6.0f }, { "drive.on", 1.0f }, { "drive.type", 0.0f }, { "drive.gain", 4.0f },
            { "mod.on", 1.0f }, { "mod.type", 4.0f }, { "mod.rate", 4.2f }, { "mod.depth", 6.0f }, { "mod.mix", 8.0f },
            { "reverb.on", 1.0f }, { "reverb.type", 2.0f }, { "reverb.decay", 1.6f }, { "reverb.mix", 1.3f } } },
        { "Reed Electric Piano", "Barking reeds with amplifier tremolo",
          { "Body", "Attack", "Edge", nullptr, "Width" }, 320, 7, 1500, 10, 1500, 8, 130.813, 1.0, 4000, 0.0,
          { { "voice.body", 6.0f }, { "drive.on", 1.0f }, { "drive.type", 1.0f }, { "drive.gain", 5.0f }, { "mod.on", 1.0f }, { "mod.type", 3.0f },
            { "mod.rate", 5.6f }, { "mod.depth", 5.0f }, { "mod.mix", 6.0f }, { "reverb.on", 1.0f }, { "reverb.type", 0.0f }, { "reverb.decay", 1.6f }, { "reverb.mix", 1.4f } } },
        { "Tonewheel Organ", "Tube preamp and rotary speaker",
          { "Body", "Click", "Bite", nullptr, "Width" }, 130, 7, 1600, 12, 1400, 8, 130.813, 1.0, 4000, 0.0,
          { { "drive.on", 1.0f }, { "drive.type", 2.0f }, { "drive.gain", 3.0f }, { "mod.type", 5.0f }, { "mod.rate", 6.9f }, { "mod.depth", 6.0f }, { "mod.mix", 5.0f },
            { "rotary.on", 1.0f }, { "reverb.on", 1.0f }, { "reverb.type", 1.0f }, { "reverb.decay", 1.1f }, { "reverb.mix", 1.2f } } },
        { "Funk Clav", "Touch wah with a biting preamp",
          { "Body", "Pluck", "Edge", "Strings", "Width" }, 260, 7, 1800, 10, 2000, 9, 130.813, 0.8, 3500, 0.6,
          { { "voice.attack", 6.5f }, { "comp.on", 1.0f }, { "comp.sustain", 4.0f }, { "wah.on", 1.0f }, { "wah.sense", 6.0f }, { "drive.on", 1.0f }, { "drive.type", 1.0f }, { "drive.gain", 3.0f }, { "drive.level", 5.5f },
            { "mod.type", 2.0f }, { "mod.rate", 0.4f }, { "mod.depth", 6.0f }, { "mod.mix", 6.0f } } },
        { "Synth & Pads", "Wide chorus, echoes and a long hall",
          { "Body", "Attack", "Air", nullptr, "Width" }, 200, 8, 1500, 12, 4000, 9, 130.813, 1.0, 4000, 0.0,
          { { "voice.tone", 5.5f }, { "voice.width", 6.5f }, { "mod.on", 1.0f }, { "mod.type", 0.0f }, { "mod.rate", 0.5f }, { "mod.depth", 6.0f }, { "mod.mix", 6.0f },
            { "delay.on", 1.0f }, { "delay.mode", 1.0f }, { "delay.time", 420.0f }, { "delay.mix", 1.6f }, { "reverb.on", 1.0f }, { "reverb.type", 3.0f }, { "reverb.decay", 4.5f }, { "reverb.mix", 2.8f } } },
        { "Hybrid Rock Piano", "Hard piano doubled by a string section",
          { "Body", "Hammer", "Edge", "Strings", "Width" }, 190, 7, 1700, 12, 2600, 9, 65.406, 2.4, 3200, 0.8,
          { { "voice.body", 4.0f }, { "voice.attack", 6.5f }, { "voice.tone", 6.5f }, { "comp.on", 1.0f }, { "comp.sustain", 2.5f }, { "layer.on", 1.0f }, { "layer.type", 0.0f },
            { "reverb.on", 1.0f }, { "reverb.type", 2.0f }, { "reverb.decay", 2.0f }, { "reverb.mix", 1.5f } } },
    } };
    return models;
}

const std::array<pedals::DriveModel, kNumKeyDrives>& keyDriveModels() noexcept {
    static const std::array<pedals::DriveModel, kNumKeyDrives> models = { {
        //                   inLow bass gmin gmax  k+    k-   clean rect g2   k2+   k2-   bell  dB  dark    bright  trim   hold
        { "Tube Warmth",     20e3,  15,  0,   24, 1.60, 0.90, 0.0, 0.0, 0,  0.0,  0.0,  1000,  0, 2500, 20000, -10.6, 0.75 },
        { "Electric Bark",   20e3,  90,  6,   32, 0.55, 1.40, 0.6, 0.0, 0,  0.0,  0.0,   850,  2, 1800, 14000, -15.1, 0.45 },
        { "Organ Overdrive", 20e3,  50,  6,   38, 1.00, 1.00, 0.0, 0.0, 4,  0.90, 0.60,  600,  2, 1500, 10000, -15.1, 0.25 },
        { "Grit",            20e3, 110,  4,   46, 0.60, 0.50, 0.0, 0.0, 8,  0.50, 0.50,  900,  1, 1000,  8000, -12.8, 0.05 },
    } };
    return models;
}

// --- Sympathetic strings ----------------------------------------------------
void SympatheticStrings::prepare(double sampleRate) {
    sr_ = sampleRate;
    for (auto& l : lines_) l.prepare(static_cast<int>(sr_ / 60.0) + 8);
    wet_.prepare(sr_, 0.040);
    send_.prepare(sr_, 0.040);
    inputA_ = lowpass(120.0, sr_);
    tune(keyboard_);
}

void SympatheticStrings::tune(int keyboard) noexcept {
    keyboard_ = keyboard;
    const auto& m = keyboards()[static_cast<size_t>(keyboard)];
    dampA_ = lowpass(m.stringDamp, sr_);
    for (size_t i = 0; i < kStrings; ++i) {
        const double period = sr_ / (m.stringHz * std::pow(2.0, static_cast<double>(i) / 12.0));
        delay_[i] = period - 1.0 - (1.0 - dampA_) / dampA_; // the damping filter is part of the loop
        loss_[i] = std::pow(10.0, -3.0 * period / (m.stringSeconds * sr_));
        lines_[i].clear();
    }
    damp_ = {};
    inputHigh_ = 0.0;
}

void SympatheticStrings::reset() noexcept { tune(keyboard_); snap_ = true; active_ = false; wet_.setImmediate(0.0f); }

void SympatheticStrings::process(double* const* ch, int nch, int n, int keyboard, double amount) noexcept {
    const auto gainOf = [](int k, double a) { return static_cast<float>(0.055 * keyboards()[static_cast<size_t>(k)].stringGain * a * (0.4 + 0.6 * a)); };
    const float want = gainOf(keyboard, amount);
    if (!active_) {
        if (want <= 0.0f) { snap_ = false; return; }
        tune(keyboard);
        active_ = true;
        send_.setImmediate(snap_ ? 1.0f : 0.0f); // the strings start to move gradually
        send_.setTarget(1.0f);
    }
    wet_.setTarget(keyboard == keyboard_ ? want : 0.0f);
    if (snap_) { wet_.setImmediate(wet_.target()); snap_ = false; }
    for (int i = 0; i < n; ++i) {
        const double in = nch > 1 ? 0.5 * (ch[0][i] + ch[1][i]) : ch[0][i];
        inputHigh_ += inputA_ * (in - inputHigh_);
        const double x = send_.next() * (in - inputHigh_);
        double left = 0.0, right = 0.0;
        for (size_t s = 0; s < kStrings; ++s) {
            damp_[s] += dampA_ * (static_cast<double>(lines_[s].read(delay_[s])) - damp_[s]);
            const double y = damp_[s] * loss_[s];
            lines_[s].push(static_cast<float>(x + y));
            const double side = (static_cast<double>(s * 5 % kStrings) + 0.5) / static_cast<double>(kStrings); // neighbours sit apart
            const double v = s % 2 != 0 ? -y : y;
            left += v * (1.0 - side);
            right += v * side;
        }
        const double g = wet_.next();
        if (nch > 1) { ch[0][i] += g * 1.4 * left; ch[1][i] += g * 1.4 * right; }
        else ch[0][i] += g * (left + right);
    }
    if (!wet_.isSmoothing() && wet_.current() <= 0.0f) active_ = false;
}

// --- Voice --------------------------------------------------------------------
void KeyVoice::prepare(double sampleRate) {
    sr_ = sampleRate;
    for (auto* s : { &body_, &tone_, &attack_, &width_ }) s->prepare(sr_, 0.030);
    fastUp_ = rate(0.0006, sr_); fastDown_ = rate(0.030, sr_);
    slowUp_ = rate(0.025, sr_); slowDown_ = rate(0.090, sr_);
    liftRate_ = rate(0.0012, sr_);
    strings_.prepare(sr_);
    select(keyboard_);
}

void KeyVoice::select(int keyboard) noexcept {
    keyboard_ = keyboard;
    const auto& m = keyboards()[static_cast<size_t>(keyboard)];
    for (auto& f : band_) { f.setCoeffs(designBiquad(FilterType::BandPass, m.bodyHz, 0.7, 0.0, sr_)); f.reset(); }
    shelfA_ = lowpass(m.toneHz, sr_);
    splitA_ = lowpass(m.attackHz, sr_);
    shelf_ = {}; split_ = {};
}

void KeyVoice::reset() noexcept {
    select(keyboard_);
    fast_ = slow_ = lift_ = 0.0;
    snap_ = true;
    strings_.reset();
}

void KeyVoice::process(double* const* ch, int nch, int n, int keyboard, const Knobs& k) noexcept {
    if (keyboard != keyboard_ && (snap_ || (!body_.isSmoothing() && !tone_.isSmoothing() && !attack_.isSmoothing()
                                           && std::fabs(body_.current()) + std::fabs(tone_.current()) + std::fabs(attack_.current()) <= 0.0f))) select(keyboard);
    const auto& m = keyboards()[static_cast<size_t>(keyboard_)];
    const double use = keyboard == keyboard_ ? 1.0 : 0.0; // another keyboard: go flat first
    const auto turn = [use](double knob) { return use * (knob * 0.2 - 1.0); };
    body_.setTarget(static_cast<float>(dbToGain(m.bodyDb * turn(k.body)) - 1.0));
    tone_.setTarget(static_cast<float>(dbToGain(m.toneDb * turn(k.tone)) - 1.0));
    attack_.setTarget(static_cast<float>(m.attackDb * turn(k.attack)));
    width_.setTarget(static_cast<float>(k.width * 0.2 - 1.0));
    if (snap_) { for (auto* s : { &body_, &tone_, &attack_, &width_ }) s->setImmediate(s->target()); snap_ = false; }
    for (int i = 0; i < n; ++i) {
        const double body = body_.next(), tone = tone_.next(), attackDb = attack_.next();
        double high[2] = {}, level = 0.0;
        for (int c = 0; c < nch; ++c) {
            const auto s = static_cast<size_t>(c);
            const double x = ch[c][i];
            shelf_[s] += shelfA_ * (x - shelf_[s]);
            ch[c][i] = x + body * static_cast<double>(band_[s].process(static_cast<float>(x))) + tone * (x - shelf_[s]);
            split_[s] += splitA_ * (ch[c][i] - split_[s]);
            high[c] = ch[c][i] - split_[s];
            level = std::max(level, std::fabs(high[c]));
        }
        // An onset is where a quick level reading runs ahead of a slow one; both sides share it.
        fast_ += (level > fast_ ? fastUp_ : fastDown_) * (level - fast_);
        slow_ += (level > slow_ ? slowUp_ : slowDown_) * (level - slow_);
        constexpr double kFloor = 3e-4;
        const double ahead = std::clamp((fast_ + kFloor) / (slow_ + kFloor) - 1.6, 0.0, 2.0) * 0.5; // 0 = steady, 1 = onset
        lift_ += liftRate_ * (ahead - lift_);
        if (attackDb > 0.0 || attackDb < 0.0) {
            const double g = dbToGain(attackDb * lift_) - 1.0;
            for (int c = 0; c < nch; ++c) ch[c][i] += g * high[c];
        }
        const double w = width_.next();
        if (nch > 1) {
            const double side = 0.5 * (ch[0][i] - ch[1][i]);
            ch[0][i] += w * side;
            ch[1][i] -= w * side;
        }
    }
    strings_.process(ch, nch, n, keyboard, k.strings * 0.1);
}

} // namespace nightrig::keysfx
