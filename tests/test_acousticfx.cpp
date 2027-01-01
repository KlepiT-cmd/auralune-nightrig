// Nightrig Acoustic FX: voice, swell, bodies, mutes, harmony, resonant strings, ensemble and the whole chain.
#include "TestFramework.h"
#include "TestUtil.h"
#include "GoldenUtil.h"
#include "nightrig/core/FFT.h"
#include "nightrig/acousticfx/NightrigAcousticFx.h"

#include <complex>
#include <filesystem>
#include <limits>

using namespace nightrig;
using namespace nrtest;
using namespace nightrig::acousticfx;

static constexpr double kFs = 48000.0;
static const char* const kSwitches[] = { "comp.on", "swell.on", "body.on", "mute.on", "drive.on", "harmony.on", "strings.on", "ensemble.on", "mod.on", "delay.on", "reverb.on" };

using Settings = std::vector<Setting>;
static void neutral(NightrigAcousticFx& m) {
    for (const char* s : kSwitches) setParam(m, s, 0);
    for (const char* k : { "voice.warmth", "voice.presence", "voice.air", "voice.attack", "voice.width" }) setParam(m, k, 5.0f);
    setParam(m, "voice.tame", 0.0f);
}
static void starter(NightrigAcousticFx& m, int k) { for (const auto& [id, v] : NightrigAcousticFx::starterSettings(k)) setParam(m, id.c_str(), v); }
static Buffer run(const Settings& s, Buffer b, double sr = kFs) {
    NightrigAcousticFx m; neutral(m); for (const auto& [id, v] : s) setParam(m, id, v);
    m.prepare(sr, 256, static_cast<int>(b.size())); render(m, b, 256); return b;
}
static double loudness(const Buffer& b) { return 10.0 * std::log10(std::pow(rms(b[0]), 2) + std::pow(rms(b.back()), 2) + 1e-30); }
static Buffer minus(Buffer a, const Buffer& b) { for (size_t c = 0; c < a.size(); ++c) for (size_t i = 0; i < a[c].size(); ++i) a[c][i] -= b[c][i]; return a; }
static double amplitude(const std::vector<float>& x, double f, size_t from, size_t count) {
    std::complex<double> s;
    for (size_t i = 0; i < count; ++i) s += static_cast<double>(x[from + i]) * (0.5 - 0.5 * std::cos(kTwoPi * static_cast<double>(i) / static_cast<double>(count))) * std::polar(1.0, -kTwoPi * f * static_cast<double>(i) / kFs);
    return 4.0 * std::abs(s) / static_cast<double>(count);
}
/** Frequency of the strongest component near f, by a fine scan. */
static double peakNear(const std::vector<float>& x, double f, double rangeCents, size_t from, size_t count) {
    double best = f, top = -1.0;
    for (double c = -rangeCents; c <= rangeCents; c += 2.0) { const double g = f * std::exp2(c / 1200.0), a = amplitude(x, g, from, count); if (a > top) { top = a; best = g; } }
    return best;
}

/** Synthesised players as test signals. Levels like a recorded track. */
struct Player {
    std::vector<float> audio;
    uint32_t seed = 5;
    explicit Player(double seconds) : audio(static_cast<size_t>(seconds * kFs), 0.0f) {}
    double noise() { seed = seed * 1664525u + 1013904223u; return static_cast<double>(seed >> 8) / 8388608.0 - 1.0; }
    void pluck(double at, double hz, double level = 0.25, double ring = 0.9) {
        for (int h = 1; h < 14 && h * hz < 9000.0; ++h) {
            const double a = level * std::sin(kPi * h * 0.19) / std::pow(h, 0.8), tau = ring / (1.0 + 0.25 * h), stretch = std::sqrt(1.0 + 1e-4 * h * h);
            for (size_t i = 0, s = static_cast<size_t>(at * kFs); s + i < audio.size(); ++i) {
                const double t = static_cast<double>(i) / kFs;
                audio[s + i] += static_cast<float>(a * std::exp(-t / tau) * std::min(1.0, t / 0.001) * std::sin(kTwoPi * h * hz * stretch * t));
            }
        }
    }
    void blow(double at, double length, double hz, double bright, double level = 0.2, double air = 0.03) {
        double phase = 0.0;
        for (size_t i = 0, s = static_cast<size_t>(at * kFs), n = static_cast<size_t>(length * kFs); i < n && s + i < audio.size(); ++i) {
            const double t = static_cast<double>(i) / kFs, env = std::min(1.0, t / 0.05) * std::min(1.0, (length - t) / 0.06);
            phase += hz * (1.0 + 0.004 * std::sin(kTwoPi * 5.4 * t) * std::min(1.0, t / 0.4)) / kFs;
            double v = 0.0; for (int h = 1; h < 24 && h * hz < 10000.0; ++h) v += std::sin(kTwoPi * h * phase) * std::pow(h, -2.2 + bright * env);
            audio[s + i] += static_cast<float>(level * env * (v + air * noise()));
        }
    }
};
static Buffer stereo(std::vector<float> x) { return { x, x }; }
static Buffer strum() { Player p(4.0); int k = 0; for (double hz : { 110.0, 164.8, 220.0, 277.2, 329.6, 440.0 }) { p.pluck(0.02 * k, hz, 0.12); p.pluck(2.0 + 0.02 * k, hz * 1.3348, 0.12); ++k; } p.pluck(1.0, 220.0); p.pluck(1.5, 247.0); p.pluck(3.0, 330.0); return stereo(p.audio); }
static Buffer melody(double root, double bright) { Player p(4.0); const double steps[] = { 0, 4, 7, 12, 7 }; for (int k = 0; k < 5; ++k) p.blow(0.75 * k, 0.7, root * std::exp2(steps[k] / 12.0), bright); return stereo(p.audio); }
static Buffer phraseFor(int instrument) {
    static const std::vector<Buffer> phrases = { strum(), melody(294, 1.2), melody(220, 1.4), melody(392, 0.4), melody(262, 1.3) };
    return phrases[static_cast<size_t>(instruments()[static_cast<size_t>(instrument)].family)];
}

TEST("acousticfx: with everything off the track passes bit-identically, only delayed") {
    for (int nch : { 1, 2 }) for (int k = 0; k < kNumInstruments; ++k) for (int q = 0; q < 3; ++q) {
        NightrigAcousticFx m; neutral(m); setParam(m, "instrument.type", static_cast<float>(k)); setParam(m, "quality", static_cast<float>(q));
        m.prepare(kFs, 256, nch);
        const auto in = noise(nch, 4096, 3); auto out = in; render(m, out, 256);
        const auto lat = static_cast<size_t>(m.latencySamples());
        bool same = true;
        for (size_t c = 0; c < in.size(); ++c) for (size_t i = lat; i < in[c].size(); ++i) same &= out[c][i] == in[c][i - lat];
        CHECK_MSG(same, std::string(instruments()[static_cast<size_t>(k)].name) + " quality " + std::to_string(q));
    }
}

TEST("acousticfx: bypass and delta line up with the wet path; latency is the same in every quality") {
    int latency = -1;
    const auto in = strum();
    for (int q = 0; q < 3; ++q) {
        NightrigAcousticFx m; setParam(m, "quality", static_cast<float>(q)); setParam(m, "bypass", 1); m.prepare(kFs, 256, 2);
        if (latency < 0) latency = m.latencySamples();
        CHECK(m.latencySamples() == latency);
        auto out = in; render(m, out, 256);
        bool same = true; for (size_t i = static_cast<size_t>(latency); i < in[0].size(); ++i) same &= out[0][i] == in[0][i - static_cast<size_t>(latency)];
        CHECK(same);
        CHECK(rms(run({ { "quality", static_cast<float>(q) }, { "delta", 1 } }, in)[0]) < 1e-9);
    }
}

TEST("acousticfx: every instrument starts near unity loudness and sounds different") {
    std::vector<Buffer> all;
    const auto common = strum();
    for (int k = 0; k < kNumInstruments; ++k) {
        const auto& model = instruments()[static_cast<size_t>(k)];
        const auto go = [k](Buffer b) { NightrigAcousticFx m; starter(m, k); m.prepare(kFs, 256, 2); render(m, b, 256); return b; };
        const auto in = phraseFor(k), out = go(in);
        if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    %-20s %+.1f dB\n", model.name, loudness(out) - loudness(in));
        CHECK_MSG(std::fabs(loudness(out) - loudness(in)) < 3.0, std::string(model.name) + " " + std::to_string(loudness(out) - loudness(in)) + " dB");
        CHECK(go(in) == out); // deterministic
        const auto same = go(common);
        for (const auto& o : all) CHECK_MSG(loudness(minus(same, o)) > loudness(same) - 20.0, model.name);
        all.push_back(same);
        NightrigAcousticFx m;
        for (const auto& [id, v] : model.starter) { const int i = m.params().indexOf(id); CHECK_MSG(i >= 0 && v >= m.params().spec(i).min && v <= m.params().spec(i).max, std::string(model.name) + ": " + id); }
    }
    NightrigAcousticFx a, b; starter(b, 0); // a fresh plugin opens as the first instrument
    for (int i = 0; i < a.params().size(); ++i) CHECK_MSG(a.params().get(i) == b.params().get(i), a.params().spec(i).id);
}

TEST("acousticfx: the voice knobs work where the instrument needs them") {
    const auto gain = [](Settings s, double f) { return db(rms(run(s, sine(1, 48000, f, kFs, 0.1f))[0], 24000) / 0.070711); };
    for (int k : { 0, 6, 8, 15 }) {
        const auto& m = instruments()[static_cast<size_t>(k)]; const auto type = static_cast<float>(k);
        CHECK_NEAR(gain({ { "instrument.type", type }, { "voice.warmth", 10 } }, m.warmHz), 9.0, 0.2);
        CHECK_NEAR(gain({ { "instrument.type", type }, { "voice.presence", 0 } }, m.presenceHz), -9.0, 0.2);
        CHECK(gain({ { "instrument.type", type }, { "voice.air", 10 } }, 16000) > 6.0);
        CHECK(std::fabs(gain({ { "instrument.type", type }, { "voice.air", 10 } }, 80)) < 0.2);
    }
    const auto narrow = run({ { "voice.width", 0 } }, noise(2, 24000, 4));
    CHECK(rms(minus(narrow, { narrow[1], narrow[0] })[0]) < 1e-6);
    const auto in = strum(); // attack: the first milliseconds of a note change, the ring does not
    const auto hard = run({ { "voice.attack", 10 } }, in), soft = run({ { "voice.attack", 0 } }, in), flat = run({}, in);
    CHECK(db(rms(hard[0], 72040, 72500) / rms(flat[0], 72040, 72500)) > 1.0); CHECK(db(rms(soft[0], 72040, 72500) / rms(flat[0], 72040, 72500)) < -1.0);
    CHECK_NEAR(db(rms(hard[0], 88000, 95000) / rms(flat[0], 88000, 95000)), 0.0, 0.6);
}

TEST("acousticfx: Tame takes squeaks and breath down and leaves the notes alone") {
    Player note(2.0); note.blow(0.0, 2.0, 330.0, 0.6, 0.2, 0.0);
    auto squeak = note.audio;
    for (size_t i = 48000; i < 52800; ++i) squeak[i] += static_cast<float>(0.15 * std::sin(kPi * static_cast<double>(i - 48000) / 4800.0) * std::sin(kTwoPi * 6500.0 * static_cast<double>(i) / kFs));
    const auto clean = run({ { "instrument.type", 6 }, { "voice.tame", 6 } }, { note.audio }), tamed = run({ { "instrument.type", 6 }, { "voice.tame", 6 } }, { squeak }), open = run({ { "instrument.type", 6 } }, { squeak });
    const double cut = db(amplitude(tamed[0], 6500, 48000, 4800) / amplitude(open[0], 6500, 48000, 4800));
    CHECK_MSG(cut < -6.0, std::to_string(cut));
    CHECK_NEAR(db(rms(clean[0], 24000, 90000) / rms(note.audio, 24000, 90000)), 0.0, 0.3);
}

TEST("acousticfx: Compressor Mix blends the untouched playing back in") {
    const auto in = strum(), off = run({}, in);
    const auto mixed = [&](float mix) { return run({ { "comp.on", 1 }, { "comp.sustain", 4 }, { "comp.mix", mix } }, in); };
    const auto full = mixed(10), half = mixed(5);
    CHECK(loudness(minus(mixed(0), off)) < -120.0);
    Buffer middle = off; for (size_t c = 0; c < 2; ++c) for (size_t i = 0; i < middle[c].size(); ++i) middle[c][i] = 0.5f * (off[c][i] + full[c][i]);
    CHECK(loudness(minus(half, middle)) < -100.0);
    CHECK(loudness(minus(full, off)) > -40.0);
}

TEST("acousticfx: the swell hides the pick and lets the note rise") {
    Player p(3.0); p.pluck(0.5, 220, 0.3, 3.0); p.pluck(1.75, 330, 0.3, 3.0);
    const Buffer in = { p.audio };
    const auto out = run({ { "swell.on", 1 }, { "swell.time", 400 } }, in), off = run({}, in);
    for (size_t at : { size_t{ 24040 }, size_t{ 84040 } }) {
        const auto change = [&](size_t from, size_t to) { return db(rms(out[0], at + from, at + to) / rms(off[0], at + from, at + to)); };
        CHECK_MSG(change(300, 1500) < -20.0, std::to_string(change(300, 1500)));
        CHECK_MSG(change(24000, 40000) > -0.5, std::to_string(change(24000, 40000)));
    }
}

TEST("acousticfx: the swell stays open while a dark low note rings on") {
    Buffer in(1, std::vector<float>(192000)); // hardly any overtones, clean track
    for (size_t i = 0; i < in[0].size(); ++i) { const double t = static_cast<double>(i) / kFs; in[0][i] = static_cast<float>(0.2 * std::min(1.0, t / 0.002) * std::exp(-t / 1.5) * std::sin(kTwoPi * 82.4 * t)); }
    const auto out = run({ { "swell.on", 1 }, { "swell.time", 400 } }, in), off = run({}, in);
    for (size_t at = 36000; at + 4800 <= in[0].size(); at += 4800) { const double change = db(rms(out[0], at, at + 4800) / rms(off[0], at, at + 4800)); CHECK_MSG(change > -0.5, std::to_string(static_cast<double>(at) / kFs) + " s: " + std::to_string(change)); }
}

TEST("acousticfx: bodies resonate where they should, scale with Size and stay as loud as the string") {
    const auto in = strum();
    for (int t = 0; t < kNumBodies; ++t) {
        const auto type = static_cast<float>(t);
        for (const auto& phrase : { in, melody(294, 1.2) }) {
            const auto out = run({ { "body.on", 1 }, { "body.type", type }, { "body.mix", 10 } }, phrase);
            if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    %-18s %+.1f dB\n", bodyName(t), loudness(out) - loudness(phrase));
            CHECK_MSG(std::fabs(loudness(out) - loudness(phrase)) < 7.0, std::string(bodyName(t)) + " " + std::to_string(loudness(out) - loudness(phrase)));
        }
    }
    Buffer click(1, std::vector<float>(48000, 0.0f)); click[0][4800] = 0.5f;
    const auto tail = [&](float ring) { const auto y = run({ { "body.on", 1 }, { "body.mix", 10 }, { "body.ring", ring } }, click); return rms(y[0], 7200, 12000) / rms(y[0], 4840, 48000); };
    CHECK(tail(10) > 3.0 * tail(0));
    const auto top = [&](float size, double lo, double hi) { const auto y = run({ { "body.on", 1 }, { "body.mix", 10 }, { "body.size", size }, { "body.ring", 9 } }, click); double best = 0, f = 0; for (double h = lo; h < hi; h *= 1.01) if (const double a = amplitude(y[0], h, 5400, 24000); a > best) { best = a; f = h; } return f; };
    CHECK_NEAR(top(5, 150, 215), 196.0, 6.0);
    CHECK_NEAR(top(10, 75, 108), 98.0, 4.0);
}

TEST("acousticfx: mutes darken or thin the tone, Close 0 is open, Motion opens them with the playing") {
    const auto gain = [](int t, float close, double f, float amp = 0.02f, float motion = 0) {
        return db(rms(run({ { "mute.on", 1 }, { "mute.type", static_cast<float>(t) }, { "mute.close", close }, { "mute.motion", motion } }, sine(1, 48000, f, kFs, amp))[0], 24000) / (0.7071 * static_cast<double>(amp)));
    };
    for (int t = 0; t < kNumMutes; ++t) for (double f : { 200.0, 1000.0, 5000.0 }) CHECK_MSG(std::fabs(gain(t, 0, f)) < 0.3, std::string(muteName(t)) + " " + std::to_string(gain(t, 0, f)));
    CHECK(gain(0, 10, 200) < -12.0); CHECK(gain(0, 10, 1900) > 4.0);       // straight: thin and bright
    CHECK(gain(2, 10, 1550) > gain(2, 10, 700) + 15.0);                    // stem: one narrow nasal peak
    CHECK(gain(3, 10, 5000) < -15.0); CHECK(gain(3, 10, 300) > -2.0);      // bucket: dark and full
    CHECK(gain(5, 10, 2600) < -6.0); CHECK(gain(5, 10, 300) > -1.0);       // sordino: soft top, body stays
    CHECK(gain(4, 10, 3000, 0.4f, 10) > gain(4, 10, 3000, 0.004f, 10) + 15.0); // plunger opens for loud notes
}

TEST("acousticfx: harmony voices are in tune, for single notes and chords") {
    struct Case { int type; double ratio; };
    for (const auto& c : { Case{ 0, 0.5 }, Case{ 1, 2.0 }, Case{ 2, 0.5 }, Case{ 2, 2.0 }, Case{ 3, 2.0 }, Case{ 4, 1.5 }, Case{ 5, 1.5 } }) for (double f : { 82.4, 233.0, 660.0 }) {
        const auto y = run({ { "harmony.on", 1 }, { "harmony.type", static_cast<float>(c.type) }, { "harmony.detune", 0 }, { "harmony.direct", 0 }, { "harmony.tone", 10 } }, sine(1, 96000, f, kFs, 0.2f));
        const double at = peakNear(y[0], f * c.ratio, 40, 24000, 65536), off = 1200.0 * std::log2(at / (f * c.ratio));
        CHECK_MSG(std::fabs(off) <= 4.0, "type " + std::to_string(c.type) + " at " + std::to_string(f) + ": " + std::to_string(off) + " cents");
        double rest = std::pow(rms(y[0], 24000, 89536), 2);
        if (c.type != 2 && c.type != 5 && c.type != 3) { rest -= 0.5 * std::pow(amplitude(y[0], at, 24000, 65536), 2); CHECK_MSG(10.0 * std::log10(std::max(1e-12, rest) / std::pow(rms(y[0], 24000, 89536), 2)) < -20.0, "type " + std::to_string(c.type) + " at " + std::to_string(f) + ": splices " + std::to_string(10.0 * std::log10(std::max(1e-12, rest) / std::pow(rms(y[0], 24000, 89536), 2)))); }
    }
    auto chord = sine(1, 96000, 220, kFs, 0.1f); const auto third = sine(1, 96000, 277.2, kFs, 0.1f), fifth = sine(1, 96000, 329.6, kFs, 0.1f);
    for (size_t i = 0; i < chord[0].size(); ++i) chord[0][i] += third[0][i] + fifth[0][i];
    const auto y = run({ { "harmony.on", 1 }, { "harmony.type", 1 }, { "harmony.detune", 0 }, { "harmony.direct", 0 } }, chord);
    for (double f : { 440.0, 554.4, 659.2 }) CHECK_MSG(amplitude(y[0], f, 24000, 65536) > 0.03, std::to_string(f) + " " + std::to_string(amplitude(y[0], f, 24000, 65536)));
    CHECK(amplitude(y[0], 220, 24000, 65536) < 0.01);
}

TEST("acousticfx: resonant strings ring in tune after the note, follow Key and Decay and never run away") {
    const auto ring = [](float key, float decay, double played) {
        Buffer b(1, std::vector<float>(144000, 0.0f)); const auto s = sine(1, 24000, played, kFs, 0.3f);
        for (size_t i = 0; i < 24000; ++i) b[0][i] = s[0][i] * static_cast<float>(std::min(1.0, static_cast<double>(std::min(i, 24000 - i)) / 2400.0)); // soft: a hard start would strike every string
        return run({ { "strings.on", 1 }, { "strings.type", 1 }, { "strings.key", key }, { "strings.decay", decay }, { "strings.level", 10 } }, b);
    };
    const double a3 = 220.0, d4 = 293.665;
    const auto y = ring(2, 3, d4); // key D, the played D4 is one of the strings
    const double found = peakNear(y[0], d4, 30, 28000, 48000);
    CHECK_MSG(std::fabs(1200.0 * std::log2(found / d4)) <= 3.0, std::to_string(1200.0 * std::log2(found / d4)) + " cents");
    CHECK_NEAR(db(amplitude(y[0], d4, 72000, 24000) / amplitude(y[0], d4, 28000, 24000)), -60.0 * (44000 / kFs) / 3.0, 2.5);
    CHECK(rms(ring(2, 0.3f, d4)[0], 72000, 96000) < 0.02 * rms(y[0], 72000, 96000));
    const double foreign = rms(ring(2, 3, d4 * 1.06)[0], 30000, 48000) / rms(y[0], 30000, 48000);
    CHECK_MSG(foreign < 0.35, std::to_string(foreign)); // a foreign note hardly moves them
    for (float tone : { 0.0f, 10.0f }) for (float tuning : { 1.0f, 4.0f }) { // nothing goes on circling, rumble included
        Buffer hit = noise(1, 240000, 11, 0.5f); std::fill(hit[0].begin() + 24000, hit[0].end(), 0.0f);
        const auto z = run({ { "strings.on", 1 }, { "strings.type", tuning }, { "strings.key", 11 }, { "strings.decay", 2 }, { "strings.tone", tone }, { "strings.level", 10 } }, hit);
        CHECK_MSG(rms(z[0], 216000) < 1e-5, std::to_string(rms(z[0], 216000)));
    }
    const auto held = run({ { "strings.on", 1 }, { "strings.type", 0 }, { "strings.key", 9 }, { "strings.decay", 12 }, { "strings.level", 10 } }, sine(1, 480000, a3, kFs, 0.3f));
    CHECK_MSG(rms(held[0], 400000) < 0.55, std::to_string(rms(held[0], 400000)));
}

TEST("acousticfx: resonant strings die away in every key and tuning at the longest Decay") {
    for (int tuning = 0; tuning < 5; ++tuning) for (int key = 0; key < 12; ++key) {
        SympatheticStrings strings; strings.prepare(kFs); strings.reset(true, tuning, key);
        auto b = noise(1, 10 * 48000, 7, 0.5f); std::fill(b[0].begin() + 14400, b[0].end(), 0.0f);
        for (int pos = 0; pos < 10 * 48000; pos += 480) { float* p = b[0].data() + pos; strings.process(&p, 1, 480, true, tuning, key, 12.0, 0.5 * (key % 3), 1.0); }
        const double fall = db(rms(b[0], 8 * 48000, 10 * 48000) / rms(b[0], 3 * 48000, 5 * 48000));
        CHECK_MSG(fall < -15.0, "tuning " + std::to_string(tuning) + " key " + std::to_string(key) + ": " + std::to_string(fall) + " dB in 5 s");
    }
}

TEST("acousticfx: every factory sound falls silent after the playing") {
    for (const auto& file : std::filesystem::directory_iterator(std::string(NIGHTRIG_PRESET_DIR) + "/acousticfx")) {
        std::ifstream f(file.path()); std::stringstream text; text << f.rdbuf();
        NightrigAcousticFx m; REQUIRE(m.loadState(text.str()).ok);
        auto b = phraseFor(m.params().getInt(m.params().indexOf("instrument.type"))); for (auto& c : b) c.resize(16 * 48000, 0.0f);
        m.prepare(kFs, 512, 2); render(m, b, 512);
        const double playing = rms(b[0], 0, 4 * 48000), early = rms(b[0], 6 * 48000, 8 * 48000), late = rms(b[0], 14 * 48000, 16 * 48000);
        CHECK_MSG(late < 1e-6 || (late < 0.1 * early && late < 0.03 * playing), file.path().filename().string() + ": " + std::to_string(db(late / playing)) + " dB of the playing, " + std::to_string(db(late / early)) + " in 8 s");
    }
}

TEST("acousticfx: the ensemble spreads one player into many without changing the pitch or the level") {
    const auto in = melody(294, 1.2);
    for (int t = 0; t < 3; ++t) for (float players : { 0.0f, 6.0f }) {
        const auto out = run({ { "ensemble.on", 1 }, { "ensemble.type", static_cast<float>(t) }, { "ensemble.players", players }, { "ensemble.mix", 6 } }, in);
        CHECK_MSG(std::fabs(loudness(out) - loudness(in)) < 2.5, std::to_string(t) + ": " + std::to_string(loudness(out) - loudness(in)));
        CHECK(rms(minus(out, { out[1], out[0] })[0]) > 0.1 * rms(out[0])); // it is wide now
        const auto y = run({ { "ensemble.on", 1 }, { "ensemble.type", static_cast<float>(t) }, { "ensemble.players", players }, { "ensemble.mix", 5 } }, sine(1, 192000, 440, kFs, 0.2f));
        const double f = peakNear(y[0], 440, 40, 30000, 150000); CHECK_MSG(std::fabs(1200.0 * std::log2(f / 440.0)) < 6.0, std::to_string(f));
    }
    const auto reeds = run({ { "ensemble.on", 1 }, { "ensemble.type", 2 }, { "ensemble.detune", 6 }, { "ensemble.mix", 10 } }, sine(1, 192000, 440, kFs, 0.2f));
    CHECK_NEAR(1200.0 * std::log2(peakNear(reeds[0], 440 * std::exp2(15.0 / 1200.0), 6, 48000, 140000) / 440.0), 15.0, 2.5); // each reed is 25 cents times Detune away
}

TEST("acousticfx: drives stay near the loudness of the track and distort more with Drive") {
    const auto in = melody(262, 1.3);
    const auto harmonics = [](int type, float gain) {
        const auto b = run({ { "drive.on", 1 }, { "drive.type", static_cast<float>(type) }, { "drive.gain", gain } }, sine(1, 48000, 440, kFs, 0.25f));
        double sum = 0.0; for (int h = 2; h < 12; ++h) sum += std::pow(amplitude(b[0], 440.0 * h, 24000, 24000), 2);
        return std::sqrt(sum) / amplitude(b[0], 440.0, 24000, 24000);
    };
    for (int t = 0; t < kNumAcousticDrives; ++t) {
        const std::string name = acousticDriveModels()[static_cast<size_t>(t)].name;
        for (float gain : { 1.0f, 5.0f, 9.0f }) {
            const double change = loudness(run({ { "drive.on", 1 }, { "drive.type", static_cast<float>(t) }, { "drive.gain", gain } }, in)) - loudness(in);
            if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    %s %.0f: %+.1f dB\n", name.c_str(), static_cast<double>(gain), change);
            CHECK_MSG(std::fabs(change) < 5.0, name + " at " + std::to_string(gain) + ": " + std::to_string(change) + " dB");
        }
        CHECK_MSG(harmonics(t, 9) > 1.2 * harmonics(t, 1), name);
    }
}

TEST("acousticfx: drive aliasing stays inside the budget (docs/dsp/nightrig-acousticfx.md)") {
    const int N = 16384, bin = static_cast<int>(1000.0 * N / kFs) | 1;
    FFT fft; fft.prepare(N);
    const double limits[] = { -60.0, -80.0, -100.0 };
    for (int t = 0; t < kNumAcousticDrives; ++t) for (int q = 0; q < 3; ++q) {
        Buffer b(1, std::vector<float>(3 * static_cast<size_t>(N)));
        for (size_t i = 0; i < b[0].size(); ++i) b[0][i] = static_cast<float>(0.5 * std::sin(kTwoPi * static_cast<double>((static_cast<long long>(i) * bin) % N) / N));
        b = run({ { "drive.on", 1 }, { "drive.type", static_cast<float>(t) }, { "drive.gain", 5 }, { "quality", static_cast<float>(q) } }, b);
        std::vector<std::complex<float>> w(static_cast<size_t>(N));
        for (int i = 0; i < N; ++i) {
            const double a = kTwoPi * i / N;
            w[static_cast<size_t>(i)] = static_cast<float>(b[0][static_cast<size_t>(2 * N + i)] * (0.35875 - 0.48829 * std::cos(a) + 0.14128 * std::cos(2 * a) - 0.01168 * std::cos(3 * a)));
        }
        fft.forward(w.data());
        double alias = 0.0, top = 0.0;
        for (int k = 10; k < static_cast<int>(20000.0 * N / kFs); ++k) {
            int r = k % bin; r = std::min(r, bin - r);
            const double v = static_cast<double>(std::abs(w[static_cast<size_t>(k)]));
            if (r > 4) alias = std::max(alias, v); else top = std::max(top, v);
        }
        const std::string name = acousticDriveModels()[static_cast<size_t>(t)].name;
        if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    %s q%d %.1f dBc\n", name.c_str(), q, db(alias / top));
        CHECK_MSG(db(alias / top) < limits[q], name + " quality " + std::to_string(q) + ": " + std::to_string(db(alias / top)));
    }
}

TEST("acousticfx: every switch, type and knob change is click-free") {
    struct Change { std::string id; float from, to; const char* on; };
    std::vector<Change> hard, soft;
    for (const char* s : kSwitches) { hard.push_back({ s, 0, 1, nullptr }); hard.push_back({ s, 1, 0, nullptr }); }
    for (int k = 1; k < kNumInstruments; ++k) hard.push_back({ "instrument.type", static_cast<float>(k - 1), static_cast<float>(k), nullptr });
    const auto types = [&](const char* id, const char* on, int count) { for (int t = 1; t < count; ++t) hard.push_back({ id, static_cast<float>(t - 1), static_cast<float>(t), on }); };
    types("body.type", "body.on", kNumBodies); types("mute.type", "mute.on", kNumMutes); types("drive.type", "drive.on", kNumAcousticDrives); types("harmony.type", "harmony.on", 6);
    types("strings.type", "strings.on", 5); types("strings.key", "strings.on", 4); types("ensemble.type", "ensemble.on", 3); types("ensemble.players", "ensemble.on", 7); types("reverb.type", "reverb.on", 4);
    hard.push_back({ "quality", 0, 2, "drive.on" }); hard.push_back({ "quality", 2, 1, "drive.on" });
    const auto knob = [&](const char* id, float lo, float hi, const char* on) { soft.push_back({ id, lo, hi, on }); soft.push_back({ id, hi, lo, on }); };
    for (const char* id : { "voice.warmth", "voice.presence", "voice.air", "voice.attack", "voice.tame", "voice.width" }) knob(id, 0, 10, nullptr);
    knob("body.size", 2, 8, "body.on"); knob("body.ring", 2, 8, "body.on"); knob("body.mix", 0, 10, "body.on");
    knob("mute.close", 0, 10, "mute.on"); knob("mute.motion", 0, 10, "mute.on"); knob("mute.level", 2, 8, "mute.on"); knob("swell.mix", 0, 10, "swell.on");
    knob("harmony.level", 0, 10, "harmony.on"); knob("harmony.direct", 0, 10, "harmony.on"); knob("harmony.tone", 2, 8, "harmony.on");
    knob("strings.level", 0, 10, "strings.on"); knob("strings.decay", 1, 6, "strings.on"); knob("strings.tone", 2, 8, "strings.on");
    knob("ensemble.mix", 0, 10, "ensemble.on"); knob("ensemble.width", 0, 10, "ensemble.on"); knob("ensemble.detune", 0, 10, "ensemble.on");
    knob("comp.mix", 0, 10, "comp.on");
    const size_t firstSoft = hard.size();
    hard.insert(hard.end(), soft.begin(), soft.end());
    for (int block : { 64, 2048 }) for (size_t k = 0; k < hard.size(); ++k) {
        const auto& c = hard[k];
        NightrigAcousticFx m; neutral(m); setParam(m, "drive.gain", 1); setParam(m, "voice.warmth", 7); setParam(m, "voice.presence", 7);
        if (c.on != nullptr) setParam(m, c.on, 1);
        setParam(m, c.id.c_str(), c.from);
        m.prepare(kFs, block, 2);
        auto b = sine(2, 73728, 110, kFs, 0.2f);
        for (int pos = 0; pos < 73728; pos += block) {
            if (pos == 49152) setParam(m, c.id.c_str(), c.to);
            float* p[2] = { b[0].data() + pos, b[1].data() + pos };
            ProcessContext ctx; ctx.channels = p; ctx.numChannels = 2; ctx.numSamples = std::min(block, 73728 - pos); m.process(ctx);
        }
        double steady = 0.0, worst = 0.0;
        for (size_t i = 24000; i < b[0].size(); ++i) {
            const double d = std::fabs(static_cast<double>(b[0][i]) - 2.0 * b[0][i - 1] + b[0][i - 2]);
            if (i < 49100 || i > 68000) steady = std::max(steady, d); else worst = std::max(worst, d);
        }
        CHECK_MSG(worst < (k < firstSoft ? 4.0 : 12.0) * steady + 2e-5, c.id + " " + std::to_string(c.from) + " to " + std::to_string(c.to) + " block " + std::to_string(block) + ": " + std::to_string(worst) + " vs " + std::to_string(steady));
    }
}

TEST("acousticfx: the result does not depend on the host block size") {
    auto all = [](int block) { NightrigAcousticFx m; for (const char* s : kSwitches) setParam(m, s, 1); m.prepare(kFs, block, 2); auto b = strum(); render(m, b, block); return b; };
    const auto reference = all(32);
    for (int block : { 64, 512, 4096 }) CHECK_MSG(all(block) == reference, std::to_string(block));
}

TEST("acousticfx: extreme settings, all rates and block sizes stay finite") {
    for (double sr : { 44100.0, 96000.0, 192000.0 }) for (int block : { 16, 777, 8192 }) for (int v = 0; v < 8; ++v) {
        NightrigAcousticFx m;
        for (int i = 0; i < m.params().size(); ++i) {
            const auto& s = m.params().spec(i);
            if (s.kind == ParamKind::Choice) m.params().set(i, static_cast<float>(v % static_cast<int>(s.choices.size())));
            else if (s.kind == ParamKind::Float) m.params().set(i, v % 4 == 3 && s.id != "comp.level" && s.id != "drive.level" && s.id != "harmony.direct" && s.id != "mute.level" ? s.min : s.max);
        }
        for (const char* s : kSwitches) setParam(m, s, 1);
        setParam(m, "in.gain", 24); setParam(m, "out.gain", 0); setParam(m, "delay.mix", 5);
        const int nch = 1 + v % 2;
        m.prepare(sr, block, nch);
        auto b = noise(nch, 16384, 7, 1.0f);
        b[0][100] = std::numeric_limits<float>::quiet_NaN(); b[0][300] = std::numeric_limits<float>::infinity();
        render(m, b, block);
        bool ok = true; for (auto& c : b) for (float x : c) ok &= std::isfinite(x) && std::fabs(x) <= 200.0f;
        CHECK_MSG(ok && rms(b[0]) > 1e-4, "sr " + std::to_string(sr) + " block " + std::to_string(block) + " variant " + std::to_string(v));
    }
}

TEST("acousticfx: changing the sample rate of a used instance equals a fresh one") {
    NightrigAcousticFx used; for (const char* s : kSwitches) setParam(used, s, 1);
    for (double sr : { 48000.0, 192000.0, 44100.0, 96000.0 }) {
        NightrigAcousticFx fresh; for (const char* s : kSwitches) setParam(fresh, s, 1);
        used.prepare(sr, 256, 2); fresh.prepare(sr, 256, 2);
        auto a = noise(2, 20000, 8), b = a; render(used, a, 256); render(fresh, b, 256);
        CHECK_MSG(a == b, std::to_string(sr));
    }
}

TEST("acousticfx: the reported tail covers what still sounds") {
    for (const Settings& s : { Settings{}, Settings{ { "body.on", 1 }, { "body.mix", 10 }, { "body.ring", 10 }, { "body.size", 10 } }, Settings{ { "harmony.on", 1 }, { "harmony.type", 0 } }, Settings{ { "ensemble.on", 1 }, { "ensemble.detune", 10 } },
                               Settings{ { "strings.on", 1 }, { "strings.decay", 2 } }, Settings{ { "reverb.on", 1 }, { "reverb.decay", 1 } }, Settings{ { "delay.on", 1 }, { "delay.feedback", 5 } }, Settings{ { "drive.on", 1 }, { "drive.type", 1 }, { "drive.gain", 10 } } }) {
        NightrigAcousticFx m; neutral(m); for (const auto& [id, v] : s) setParam(m, id, v);
        const double tail = m.tailSeconds(); CHECK(tail < 9.0);
        auto b = noise(2, 24000 + static_cast<int>(kFs * (tail + 0.2)), 6);
        for (auto& c : b) std::fill(c.begin() + 24000, c.end(), 0.0f);
        m.prepare(kFs, 256, 2); render(m, b, 256);
        const auto end = 24000 + static_cast<size_t>(kFs * tail);
        const double left = db(rms(b[0], end, end + 4800) / rms(b[0], 12000, 24000));
        CHECK_MSG(left < -50.0, std::string(s.empty() ? "idle" : s[0].id) + ": " + std::to_string(left) + " dB");
    }
}

TEST("params: acoustic fx ids match the golden list") {
    NightrigAcousticFx m;
    const std::string path = std::string(NIGHTRIG_GOLDEN_DIR) + "/acousticfx_param_ids.txt";
    if (std::getenv("NIGHTRIG_UPDATE_GOLDEN") != nullptr && !std::filesystem::exists(path)) { std::ofstream f(path); f << "# Nightrig Acoustic FX parameter IDs. STABLE FOREVER: append only.\n"; for (const auto& s : m.params().specs()) f << s.id << ' ' << s.numericId << '\n'; }
    std::ifstream golden(path); REQUIRE(golden.good());
    std::string line; int checked = 0;
    while (std::getline(golden, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ls(line); std::string id; int num = 0; ls >> id >> num;
        const int i = m.params().indexOf(id);
        CHECK_MSG(i >= 0 && m.params().spec(i).numericId == num, id);
        ++checked;
    }
    CHECK(checked == m.params().size());
}

TEST("state: acoustic fx round trip, stored state and factory presets for every instrument") {
    NightrigAcousticFx a, b; starter(a, 14); setParam(a, "strings.key", 9); setParam(a, "swell.time", 333);
    CHECK(b.loadState(a.saveState()).ok);
    for (int i = 0; i < a.params().size(); ++i) CHECK(a.params().get(i) == b.params().get(i));
    std::ifstream f(std::string(NIGHTRIG_GOLDEN_DIR) + "/acousticfx_state_v1.nrstate"); REQUIRE(f.good());
    std::stringstream text; text << f.rdbuf();
    NightrigAcousticFx c; CHECK(c.loadState(text.str()).ok);
    CHECK(c.params().getInt(c.params().indexOf("instrument.type")) == 14); CHECK(c.params().getInt(c.params().indexOf("strings.key")) == 9);
    std::array<int, kNumInstruments> seen{};
    for (const auto& e : std::filesystem::directory_iterator(std::string(NIGHTRIG_PRESET_DIR) + "/acousticfx")) {
        if (e.path().extension() != ".nrpreset") continue;
        std::ifstream p(e.path()); std::stringstream s; s << p.rdbuf();
        NightrigAcousticFx m; auto r = m.loadState(s.str());
        CHECK_MSG(r.ok && !r.meta["name"].empty(), e.path().string());
        const int k = m.params().getInt(m.params().indexOf("instrument.type"));
        ++seen[static_cast<size_t>(k)];
        const auto in = phraseFor(k); auto out = in; m.prepare(kFs, 256, 2); render(m, out, 256);
        if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    %-36s %+.1f dB\n", e.path().filename().string().c_str(), loudness(out) - loudness(in));
        CHECK_MSG(std::fabs(loudness(out) - loudness(in)) < 5.0, e.path().filename().string() + " " + std::to_string(loudness(out) - loudness(in)));
    }
    for (int n : seen) CHECK(n >= 1);
}

TEST("golden: acoustic fx reference renders match stored fingerprints") {
    std::map<std::string, std::vector<double>> now;
    auto add = [&](const std::string& name, int instrument, const Settings& settings) {
        NightrigAcousticFx m; starter(m, instrument); for (const auto& [id, v] : settings) setParam(m, id, v);
        auto b = phraseFor(instrument); for (auto& c : b) c.resize(48000);
        m.prepare(kFs, 512, 2); render(m, b, 512);
        for (auto& ch : b) for (size_t w = 0; w + 2048 <= ch.size(); w += 2048) now[name].push_back(rms(ch, w, w + 2048));
    };
    for (int k = 0; k < kNumInstruments; ++k) add("instrument" + std::to_string(k), k, {});
    for (int t = 0; t < kNumBodies; ++t) add("body" + std::to_string(t), 0, { { "body.on", 1 }, { "body.type", static_cast<float>(t) }, { "body.mix", 8 } });
    for (int t = 0; t < kNumMutes; ++t) add("mute" + std::to_string(t), 8, { { "mute.on", 1 }, { "mute.type", static_cast<float>(t) }, { "mute.motion", 4 } });
    for (int t = 0; t < kNumAcousticDrives; ++t) add("drive" + std::to_string(t), 11, { { "drive.type", static_cast<float>(t) }, { "drive.gain", 6 } });
    for (int t = 0; t < 6; ++t) add("harmony" + std::to_string(t), 0, { { "harmony.on", 1 }, { "harmony.type", static_cast<float>(t) } });
    for (int t = 0; t < 5; ++t) add("strings" + std::to_string(t), 4, { { "strings.type", static_cast<float>(t) }, { "strings.key", static_cast<float>(2 * t) } });
    for (int t = 0; t < 3; ++t) add("ensemble" + std::to_string(t), 7, { { "ensemble.type", static_cast<float>(t) } });
    add("swell", 0, { { "swell.on", 1 } });
    checkFingerprints(std::string(NIGHTRIG_GOLDEN_DIR) + "/acousticfx_render_fingerprints.txt", "Nightrig Acoustic FX", now);
}
