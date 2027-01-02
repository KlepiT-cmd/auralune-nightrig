// Nightrig Vocal FX: pitch engine, clean-up, tone, leveller, voice effects and the whole chain.
#include "TestFramework.h"
#include "TestUtil.h"
#include "GoldenUtil.h"
#include "nightrig/core/FFT.h"
#include "nightrig/vocalfx/NightrigVocalFx.h"

#include <complex>
#include <filesystem>
#include <limits>

using namespace nightrig;
using namespace nrtest;
using namespace nightrig::vocalfx;

static constexpr double kFs = 48000.0;
static const char* const kSwitches[] = { "clean.on", "tune.on", "comp.on", "drive.on", "harmony.on", "robot.on", "double.on", "speaker.on", "chop.on", "mod.on", "delay.on", "reverb.on" };

using Settings = std::initializer_list<std::pair<const char*, float>>;
static void neutral(NightrigVocalFx& m) {
    for (const char* s : kSwitches) setParam(m, s, 0);
    for (int k = 0; k < kNumVoiceKnobs; ++k) setParam(m, NightrigVocalFx::voiceKnobId(k), 5.0f);
}
static void starter(NightrigVocalFx& m, int voice) { for (const auto& [id, v] : NightrigVocalFx::starterSettings(voice)) setParam(m, id.c_str(), v); }
static Buffer run(Buffer b, Settings s, double sr = kFs) { // neutral plus these settings, latency removed
    NightrigVocalFx m; neutral(m); for (const auto& [id, v] : s) setParam(m, id, v);
    m.prepare(sr, 256, static_cast<int>(b.size()));
    const auto lat = static_cast<size_t>(m.latencySamples());
    for (auto& c : b) c.resize(c.size() + lat);
    render(m, b, 256);
    for (auto& c : b) c.erase(c.begin(), c.begin() + static_cast<std::ptrdiff_t>(lat));
    return b;
}
static double loudness(const Buffer& b) { return 10.0 * std::log10(std::pow(rms(b[0]), 2) + std::pow(rms(b.back()), 2) + 1e-30); }
static Buffer minus(Buffer a, const Buffer& b) { for (size_t c = 0; c < a.size(); ++c) for (size_t i = 0; i < a[c].size(); ++i) a[c][i] -= b[c][i]; return a; }
static double amplitude(const std::vector<float>& x, double f, size_t from, size_t count, double sr = kFs) {
    std::complex<double> s;
    for (size_t i = 0; i < count; ++i) s += static_cast<double>(x[from + i]) * (0.5 - 0.5 * std::cos(kTwoPi * static_cast<double>(i) / static_cast<double>(count))) * std::polar(1.0, -kTwoPi * f * static_cast<double>(i) / sr);
    return 4.0 * std::abs(s) / static_cast<double>(count);
}
static double hertz(double note) { return 440.0 * std::pow(2.0, (note - 69.0) / 12.0); }
/** Pitch as a MIDI note: the comb of the first harmonics that catches the most, searched around a guess. */
static double pitchNear(const std::vector<float>& x, double guess, size_t from, size_t count, double range = 1.0) {
    double best = -1.0, found = 0.0;
    for (double n = guess - range; n <= guess + range; n += 0.02) {
        double sum = 0.0; for (int h = 1; h <= 4; ++h) sum += amplitude(x, h * hertz(n), from, count);
        if (sum > best) { best = sum; found = n; }
    }
    return found;
}

/** A synthesised singer: harmonics under formants, sibilants, breaths and pops. */
struct Singer {
    Buffer audio;
    double sr;
    uint32_t seed = 5;
    explicit Singer(double seconds, double rate = kFs) : audio(2, std::vector<float>(static_cast<size_t>(rate * seconds), 0.0f)), sr(rate) {}
    double noise() { seed = seed * 1664525u + 1013904223u; return static_cast<double>(seed >> 8) / 8388608.0 - 1.0; }
    static double vowel(double f, int which) { // a, e, i, o
        static constexpr double kF[4][3] = { { 750, 1200, 2600 }, { 480, 1900, 2600 }, { 300, 2300, 3000 }, { 450, 850, 2500 } };
        double g = 0.0; const double level[3] = { 1.0, 0.5, 0.25 };
        for (int k = 0; k < 3; ++k) { const double d = (f - kF[which][k]) / (60.0 + 0.05 * kF[which][k]); g += level[k] / (1.0 + d * d); }
        return g + 0.02;
    }
    template <typename Pitch> void sing(double at, double length, double level, int which, Pitch&& note) {
        const auto start = static_cast<size_t>(at * sr);
        double phase = 0.0;
        for (size_t i = 0; i < static_cast<size_t>(length * sr) && start + i < audio[0].size(); ++i) {
            const double t = static_cast<double>(i) / sr, f = hertz(note(t));
            phase += f / sr; phase -= std::floor(phase);
            double v = 0.0;
            for (int h = 1; h * f < std::min(8000.0, 0.45 * sr); ++h) v += vowel(h * f, which) / std::sqrt(h) * std::sin(kTwoPi * std::fmod(h * phase, 1.0));
            const double env = std::min({ 1.0, t / 0.03, (length - t) / 0.05 });
            add(start + i, 0.6 * level * env * v);
        }
    }
    void note(double at, double length, double pitch, double level = 0.4, int which = 0, double vibrato = 0.25) {
        sing(at, length, level, which, [=](double t) { return pitch + vibrato * std::sin(kTwoPi * 5.5 * t); });
    }
    void ess(double at, double length = 0.12, double level = 0.25) {
        double low = 0.0, low2 = 0.0; const double a = 1.0 - std::exp(-kTwoPi * 5500.0 / sr);
        hiss(at, length, level, [&](double w) { low += a * (w - low); const double h = w - low; low2 += a * (h - low2); return h - low2; });
    }
    void breath(double at, double length = 0.3, double level = 0.03) {
        double low = 0.0; const double a = 1.0 - std::exp(-kTwoPi * 2500.0 / sr);
        hiss(at, length, level, [&](double w) { low += a * (w - low); return 2.0 * low; });
    }
    void pop(double at, double level = 0.5) {
        const auto start = static_cast<size_t>(at * sr);
        for (size_t i = 0; i < static_cast<size_t>(0.08 * sr); ++i) { const double t = static_cast<double>(i) / sr; add(start + i, level * std::sin(kTwoPi * 45.0 * t) * std::exp(-t / 0.025)); }
    }
private:
    void add(size_t i, double v) { if (i < audio[0].size()) for (auto& c : audio) c[i] += static_cast<float>(v); }
    template <typename Filter> void hiss(double at, double length, double level, Filter&& f) {
        const auto start = static_cast<size_t>(at * sr);
        for (size_t i = 0; i < static_cast<size_t>(length * sr) && start + i < audio[0].size(); ++i) { const double t = static_cast<double>(i) / sr; add(start + i, level * std::min({ 1.0, t / 0.01, (length - t) / 0.02 }) * f(noise())); }
    }
};
/** Two bars at 120 bpm: a phrase with every kind of sound in it. */
static Buffer phrase(double seconds = 4.0) {
    Singer s(seconds);
    for (double t = 0.0; t < seconds; t += 2.0) {
        s.note(t + 0.05, 0.40, 57.2, 0.40, 0); s.ess(t + 0.45); s.note(t + 0.56, 0.42, 60.3, 0.45, 1); s.pop(t + 1.0, 0.25);
        s.note(t + 1.02, 0.45, 63.8, 0.40, 2); s.breath(t + 1.52, 0.2); s.note(t + 1.75, 0.24, 61.9, 0.35, 3);
    }
    return s.audio;
}

TEST("vocalfx: with everything off the track passes bit-identically, only delayed") {
    for (int nch : { 1, 2 }) for (int v = 0; v < kNumVoices; ++v) for (int q = 0; q < 3; ++q) {
        NightrigVocalFx m; neutral(m); setParam(m, "voice.type", static_cast<float>(v)); setParam(m, "quality", static_cast<float>(q));
        m.prepare(kFs, 256, nch);
        const auto in = noise(nch, 8192, 3); auto out = in; render(m, out, 256);
        const auto lat = static_cast<size_t>(m.latencySamples());
        bool same = true;
        for (size_t c = 0; c < in.size(); ++c) for (size_t i = lat; i < in[c].size(); ++i) same &= out[c][i] == in[c][i - lat];
        CHECK_MSG(same, std::string(voices()[static_cast<size_t>(v)].name) + " quality " + std::to_string(q));
    }
}

TEST("vocalfx: latency is exact with and without Tune, also for bypass and delta") {
    const auto in = phrase(1.0);
    for (int q = 0; q < 3; ++q) for (float tune : { 0.0f, 1.0f }) {
        NightrigVocalFx m; setParam(m, "quality", static_cast<float>(q)); setParam(m, "tune.on", tune); setParam(m, "bypass", 1); m.prepare(kFs, 256, 2);
        CHECK(m.latencySamples() == (tune > 0 ? 1000 : 40));
        auto out = in; render(m, out, 256); const auto lat = static_cast<size_t>(m.latencySamples());
        bool same = true; for (size_t i = lat; i < in[0].size(); ++i) same &= out[0][i] == in[0][i - lat];
        CHECK(same);
        const auto drive = run(in, { { "quality", static_cast<float>(q) }, { "drive.on", 1 }, { "drive.gain", 0 }, { "drive.tone", 10 }, { "drive.mix", 5 }, { "tune.on", tune } });
        CHECK_MSG(loudness(drive) > loudness(in) - 3.0, "drive and direct path cancel at quality " + std::to_string(q)); // in step
    }
    // Consonants run through Tune unchanged, exactly in time.
    const auto hiss = noise(2, 24000, 4, 0.1f); const auto tuned = run(hiss, { { "tune.on", 1 } });
    double worst = 0.0; for (size_t i = 2000; i < 22000; ++i) worst = std::max(worst, std::fabs(static_cast<double>(tuned[1][i]) - static_cast<double>(hiss[1][i])));
    CHECK_MSG(worst < 1e-5, std::to_string(worst));
}

TEST("vocalfx: the tracker reads the pitch of low and high voices at every sample rate") {
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (double note : { 38.3, 45.0, 57.4, 69.2, 81.0 }) for (int vowel = 0; vowel < 4; ++vowel) {
        Singer s(0.4, sr); s.note(0.0, 0.4, note, 0.3, vowel, 0.0);
        PitchTracker t; t.prepare(sr); double worst = 0.0; int heard = 0, seen = 0;
        for (size_t i = 0; i < s.audio[0].size(); ++i) {
            t.push(s.audio[0][i], static_cast<std::int64_t>(i), {});
            if (i > static_cast<size_t>(0.08 * sr) && i < static_cast<size_t>(0.35 * sr) && i % 480 == 0) { ++seen; if (t.latest().voiced()) { ++heard; worst = std::max(worst, std::fabs(t.latest().note - note)); } }
        }
        CHECK_MSG(heard == seen && worst < 0.06, std::to_string(sr) + " Hz, note " + std::to_string(note) + ", vowel " + std::to_string(vowel) + ": " + std::to_string(heard) + "/" + std::to_string(seen) + ", off by " + std::to_string(worst));
    }
    Singer s(1.0); s.ess(0.1, 0.4); s.breath(0.6, 0.3, 0.05); // no pitch in these
    PitchTracker t; t.prepare(kFs); int voiced = 0;
    for (size_t i = 0; i < s.audio[0].size(); ++i) { t.push(s.audio[0][i], static_cast<std::int64_t>(i), {}); if (i % 192 == 0 && t.latest().voiced()) ++voiced; }
    CHECK_MSG(voiced <= 5, std::to_string(voiced));
}

TEST("vocalfx: scales and harmony intervals are right") {
    CHECK(nearestNote(61.4, 0, Scale::Chromatic) == 61); CHECK(nearestNote(61.4, 0, Scale::Major) == 62); CHECK(nearestNote(63.4, 0, Scale::Minor) == 63);
    CHECK(nearestNote(70.8, 9, Scale::HarmonicMinor) == 71); CHECK(nearestNote(68.2, 9, Scale::HarmonicMinor) == 68); CHECK(nearestNote(68.2, 9, Scale::Minor) == 69);
    CHECK(scaleInterval(60, 2, 0, Scale::Major) == 4); CHECK(scaleInterval(62, 2, 0, Scale::Major) == 3); CHECK(scaleInterval(60, -2, 0, Scale::Major) == -3);
    CHECK(scaleInterval(60, 4, 0, Scale::Minor) == 7); CHECK(scaleInterval(65, 7, 0, Scale::Minor) == 12); CHECK(scaleInterval(65, -7, 0, Scale::Minor) == -12);
    CHECK(scaleInterval(61, 2, 0, Scale::Chromatic) == 4); CHECK(scaleInterval(61, -2, 0, Scale::Chromatic) == -3);
}

TEST("vocalfx: Tune pulls the voice to the note, slowly or at once") {
    Singer s(2.0); s.note(0.1, 1.8, 57.35, 0.4, 0, 0.0);
    CHECK_NEAR(pitchNear(run(s.audio, { { "tune.on", 1 }, { "tune.amount", 10 }, { "tune.speed", 10 } })[0], 57.2, 40000, 19200), 57.0, 0.03);
    CHECK_NEAR(pitchNear(run(s.audio, { { "tune.on", 1 }, { "tune.amount", 5 }, { "tune.speed", 10 } })[0], 57.2, 40000, 19200), 57.175, 0.04);
    CHECK_NEAR(pitchNear(run(s.audio, { { "tune.on", 1 }, { "tune.amount", 0 } })[0], 57.2, 40000, 19200), 57.35, 0.03);
    // 57.6 lies nearest to 58, which is not in C major: up to 57 again.
    Singer k(2.0); k.note(0.1, 1.8, 57.6, 0.4, 0, 0.0);
    CHECK_NEAR(pitchNear(run(k.audio, { { "tune.on", 1 }, { "tune.amount", 10 }, { "tune.speed", 10 }, { "song.scale", 1 } })[0], 57.3, 40000, 19200), 57.0, 0.03);
    // Vibrato survives a slow Tune and disappears under a hard one. A steady tone concentrates its energy in one line.
    Singer v(2.0); v.note(0.1, 1.8, 57.1, 0.4, 0, 0.3);
    const auto line = [](const Buffer& b) { double top = 0.0; for (double n = 56.5; n < 58.0; n += 0.05) top = std::max(top, amplitude(b[0], 6 * hertz(n), 40000, 38400)); return db(top); };
    const double before = line(v.audio), slow = line(run(v.audio, { { "tune.on", 1 }, { "tune.amount", 10 }, { "tune.speed", 1 } })), hard = line(run(v.audio, { { "tune.on", 1 }, { "tune.amount", 10 }, { "tune.speed", 10 } }));
    CHECK_MSG(std::fabs(slow - before) < 2.0, std::to_string(slow - before)); CHECK_MSG(hard > before + 3.0, std::to_string(hard - before));
}

/** Centre of the first formant of a voice on this note: the harmonics weighted by their power. */
static double formantOf(const std::vector<float>& x, double note, double lo, double hi) {
    double sum = 0.0, power = 0.0;
    for (int h = 1; h * hertz(note) < hi; ++h) if (h * hertz(note) > lo) { const double p = std::pow(amplitude(x, h * hertz(note), 40000, 19200), 2); sum += p * h * hertz(note); power += p; }
    return sum / power;
}

TEST("vocalfx: Shift moves the pitch and keeps the formants, Formant does the reverse, loudness stays") {
    Singer s(2.0); s.note(0.1, 1.8, 50.0, 0.4, 0, 0.0);
    const double home = formantOf(s.audio[0], 50.0, 400, 2000);
    for (float shift : { -7.0f, -3.0f, 4.0f, 7.0f }) {
        const auto out = run(s.audio, { { "tune.on", 1 }, { "tune.amount", 10 }, { "tune.shift", shift } });
        const double note = 50.0 + static_cast<double>(shift);
        CHECK_NEAR(pitchNear(out[0], note, 40000, 19200, 0.5), note, 0.04);
        CHECK_MSG(std::fabs(formantOf(out[0], note, 400, 2000) / home - 1.0) < 0.12, std::to_string(shift) + ": " + std::to_string(formantOf(out[0], note, 400, 2000)) + " vs " + std::to_string(home));
        CHECK_MSG(std::fabs(loudness(out) - loudness(s.audio)) < 3.0, std::to_string(shift) + ": " + std::to_string(loudness(out) - loudness(s.audio)) + " dB");
    }
    for (float formant : { -4.0f, 4.0f }) {
        const auto out = run(s.audio, { { "tune.on", 1 }, { "tune.amount", 0 }, { "tune.formant", formant } });
        CHECK_NEAR(pitchNear(out[0], 50.0, 40000, 19200, 0.5), 50.0, 0.04);
        CHECK_MSG(std::fabs(formantOf(out[0], 50.0, 300, 2600) / formantOf(s.audio[0], 50.0, 300, 2600) / std::pow(2.0, static_cast<double>(formant) / 12.0) - 1.0) < 0.10, std::to_string(formant));
        CHECK(std::fabs(loudness(out) - loudness(s.audio)) < 3.0);
    }
}

TEST("vocalfx: a steady voice stays clean through the pitch engine") {
    for (double note : { 42.0, 57.0, 72.0 }) for (float shift : { 0.0f, 3.0f }) {
        Singer s(2.0); s.note(0.1, 1.8, note, 0.4, 0, 0.0);
        const auto out = run(s.audio, { { "tune.on", 1 }, { "tune.amount", 0 }, { "tune.shift", shift } });
        const double f = hertz(note + static_cast<double>(shift));
        double wanted = 0.0, between = 0.0; // on the harmonics and half way between them
        for (int h = 1; h * f < 6000; ++h) { wanted += std::pow(amplitude(out[0], h * f, 40000, 38400), 2); between += std::pow(amplitude(out[0], (h + 0.5) * f, 40000, 38400), 2); }
        if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    note %.0f shift %.0f: %.1f dB\n", note, static_cast<double>(shift), 0.5 * db(between / wanted));
        CHECK_MSG(0.5 * db(between / wanted) < -50.0, std::to_string(note) + " " + std::to_string(shift) + ": " + std::to_string(0.5 * db(between / wanted)));
    }
}

TEST("vocalfx: harmonies sing the right notes of the scale, panned apart") {
    Singer s(2.0); s.note(0.1, 1.8, 60.0, 0.4, 0, 0.0);
    struct Case { float type; std::vector<double> notes; };
    for (const Case& c : { Case{ 0, { 64 } }, Case{ 1, { 57 } }, Case{ 2, { 67 } }, Case{ 3, { 72 } }, Case{ 4, { 48 } }, Case{ 5, { 64, 67 } }, Case{ 6, { 64, 57 } }, Case{ 7, { 64, 67, 48 } } }) {
        const auto out = minus(run(s.audio, { { "harmony.on", 1 }, { "harmony.type", c.type }, { "song.scale", 1 }, { "harmony.spread", 0 } }), s.audio);
        for (double n : c.notes) CHECK_MSG(db(amplitude(out[0], hertz(n), 40000, 19200) / amplitude(out[0], hertz(n + 1), 40000, 19200)) > 20.0, "type " + std::to_string(c.type) + " note " + std::to_string(n));
        CHECK_MSG(loudness(out) < loudness(s.audio) + 1.0 && loudness(out) > loudness(s.audio) - 12.0, std::to_string(c.type) + " " + std::to_string(loudness(out) - loudness(s.audio)));
    }
    const auto wide = minus(run(s.audio, { { "harmony.on", 1 }, { "harmony.type", 5 }, { "song.scale", 1 }, { "harmony.spread", 10 } }), s.audio);
    CHECK(amplitude(wide[0], hertz(64), 40000, 19200) > 5.0 * amplitude(wide[1], hertz(64), 40000, 19200));
    CHECK(amplitude(wide[1], hertz(67), 40000, 19200) > 5.0 * amplitude(wide[0], hertz(67), 40000, 19200));
    Singer d(2.0); d.note(0.1, 1.8, 62.0, 0.4, 0, 0.0); // on D the third of C major is a minor one
    const auto minor = minus(run(d.audio, { { "harmony.on", 1 }, { "harmony.type", 0 }, { "song.scale", 1 } }), d.audio);
    CHECK(amplitude(minor[0], hertz(65), 40000, 19200) > 10.0 * amplitude(minor[0], hertz(66), 40000, 19200));
}

TEST("vocalfx: clean-up tames sibilants, pops, breaths and noise and leaves the vowels alone") {
    Singer s(4.0); s.note(0.1, 0.8, 55.0); s.ess(1.0, 0.2); s.pop(1.4, 0.4); s.breath(1.8, 0.4); s.note(2.4, 0.8, 58.0); s.breath(3.4, 0.5, 0.002);
    const auto change = [&](const Buffer& b, double from, double to) { const auto a = static_cast<size_t>(from * kFs), z = static_cast<size_t>(to * kFs); return db(rms(b[0], a, z) / rms(s.audio[0], a, z)); };
    const auto clean = [&](Settings x) { return run(s.audio, x); };
    const auto essed = clean({ { "clean.on", 1 }, { "clean.lowcut", 20 }, { "clean.deess", 8 }, { "clean.depop", 0 } });
    CHECK_MSG(change(essed, 1.02, 1.18) < -7.0, std::to_string(change(essed, 1.02, 1.18))); CHECK_NEAR(change(essed, 0.2, 0.8), 0.0, 0.3);
    const auto popped = clean({ { "clean.on", 1 }, { "clean.lowcut", 20 }, { "clean.deess", 0 }, { "clean.depop", 10 } });
    CHECK_MSG(change(popped, 1.4, 1.48) < -8.0, std::to_string(change(popped, 1.4, 1.48))); CHECK_NEAR(change(popped, 0.2, 0.8), 0.0, 0.4);
    const auto held = clean({ { "clean.on", 1 }, { "clean.lowcut", 20 }, { "clean.deess", 0 }, { "clean.depop", 0 }, { "clean.breath", 10 } });
    CHECK_MSG(change(held, 1.95, 2.15) < -15.0, std::to_string(change(held, 1.95, 2.15))); CHECK_NEAR(change(held, 2.5, 3.1), 0.0, 0.2); CHECK_NEAR(change(held, 1.02, 1.18), 0.0, 1.0);
    const auto gated = clean({ { "clean.on", 1 }, { "clean.lowcut", 20 }, { "clean.deess", 0 }, { "clean.depop", 0 }, { "clean.gate", -45 } });
    CHECK_MSG(change(gated, 3.7, 3.85) < -25.0, std::to_string(change(gated, 3.7, 3.85))); CHECK_NEAR(change(gated, 0.2, 0.8), 0.0, 0.2);
    auto gain = [](float cut, double f) { return db(rms(run(sine(1, 48000, f, kFs, 0.1f), { { "clean.on", 1 }, { "clean.lowcut", cut }, { "clean.deess", 0 }, { "clean.depop", 0 } })[0], 24000) / 0.070711); };
    CHECK_NEAR(gain(100, 100), -3.0, 0.2); CHECK(gain(200, 50) < -23.0); CHECK_NEAR(gain(100, 1000), 0.0, 0.1);
}

TEST("vocalfx: the tone knobs act where the voice model says") {
    auto gain = [](Settings s, double f) { return db(rms(run(sine(1, 48000, f, kFs, 0.05f), s)[0], 24000) / 0.0353553); };
    for (int v = 0; v < kNumVoices; ++v) {
        const auto& m = voices()[static_cast<size_t>(v)]; const auto type = static_cast<float>(v);
        CHECK_NEAR(gain({ { "voice.type", type }, { "voice.chest", 10 } }, m.chestHz), 10.0, 0.2); CHECK_NEAR(gain({ { "voice.type", type }, { "voice.nose", 0 } }, m.noseHz), -10.0, 0.2);
        CHECK_NEAR(gain({ { "voice.type", type }, { "voice.presence", 8 } }, m.presenceHz), 6.0, 0.2); CHECK(gain({ { "voice.type", type }, { "voice.air", 10 } }, 17000) > 4.5);
        CHECK(std::fabs(gain({ { "voice.type", type }, { "voice.air", 10 } }, 200)) < 0.3);
    }
    auto b = noise(2, 24000, 5); for (size_t i = 0; i < b[0].size(); ++i) b[1][i] *= 0.3f;
    const auto mono = run(b, { { "voice.width", 0 } }); CHECK(rms(minus(mono, { mono[1], mono[0] })[0]) < 1e-6);
}

TEST("vocalfx: the leveller evens out phrases, keeps the picture and the loudness") {
    Singer s(4.0); s.note(0.1, 1.6, 55.0, 0.6); s.note(2.1, 1.6, 55.0, 0.1);
    for (size_t i = 0; i < s.audio[0].size(); ++i) s.audio[1][i] = 0.25f * s.audio[0][i];
    const auto range = [](const Buffer& b) { return db(rms(b[0], 38400, 72000) / rms(b[0], 134400, 168000)); };
    const auto full = run(s.audio, { { "comp.on", 1 }, { "comp.squash", 8 } }), half = run(s.audio, { { "comp.on", 1 }, { "comp.squash", 8 }, { "comp.mix", 5 } });
    CHECK_NEAR(range(s.audio), 15.6, 0.5); CHECK_MSG(range(full) < 8.0, std::to_string(range(full))); CHECK(range(half) > range(full) + 0.5); CHECK(range(half) < 15.0);
    double worst = 0.0; for (size_t i = 0; i < full[0].size(); ++i) worst = std::max(worst, std::fabs(static_cast<double>(full[1][i]) - 0.25 * static_cast<double>(full[0][i])));
    CHECK(worst < 1e-6);
    const auto in = phrase();
    for (float squash : { 1.0f, 5.0f, 9.0f }) { const double d = loudness(run(in, { { "comp.on", 1 }, { "comp.squash", squash } })) - loudness(in); CHECK_MSG(std::fabs(d) < 3.5, std::to_string(squash) + ": " + std::to_string(d)); }
}

TEST("vocalfx: drives and small speakers stay near the loudness of the voice") {
    const auto in = phrase();
    for (int t = 0; t < kNumVocalDrives; ++t) for (float gain : { 1.0f, 5.0f, 9.0f }) {
        const double d = loudness(run(in, { { "drive.on", 1 }, { "drive.type", static_cast<float>(t) }, { "drive.gain", gain } })) - loudness(in);
        if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    %s %.0f: %.1f dB\n", vocalDriveModels()[static_cast<size_t>(t)].name, static_cast<double>(gain), d);
        CHECK_MSG(std::fabs(d) < 5.0, std::string(vocalDriveModels()[static_cast<size_t>(t)].name) + " at " + std::to_string(gain) + ": " + std::to_string(d) + " dB");
    }
    for (int t = 0; t < 5; ++t) for (float dirt : { 0.0f, 4.0f, 10.0f }) {
        const double d = loudness(run(in, { { "speaker.on", 1 }, { "speaker.type", static_cast<float>(t) }, { "speaker.dirt", dirt } })) - loudness(in);
        if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    speaker %d %.0f: %.1f dB\n", t, static_cast<double>(dirt), d);
        CHECK_MSG(std::fabs(d) < 6.0, "speaker " + std::to_string(t) + " at " + std::to_string(dirt) + ": " + std::to_string(d) + " dB");
    }
    const auto low = sine(1, 24000, 80, kFs, 0.2f), high = sine(1, 24000, 9000, kFs, 0.2f);
    for (int t = 0; t < 4; ++t) { CHECK(rms(run(low, { { "speaker.on", 1 }, { "speaker.type", static_cast<float>(t) } })[0], 12000) < 0.02); CHECK(rms(run(high, { { "speaker.on", 1 }, { "speaker.type", static_cast<float>(t) } })[0], 12000) < 0.02); }
}

TEST("vocalfx: drive aliasing stays inside the budget (docs/dsp/nightrig-vocalfx.md)") {
    const int N = 16384, bin = static_cast<int>(1000.0 * N / kFs) | 1;
    FFT fft; fft.prepare(N);
    const double limits[] = { -60.0, -80.0, -100.0 };
    for (int t = 0; t < kNumVocalDrives; ++t) for (int q = 0; q < 3; ++q) {
        NightrigVocalFx m; neutral(m); setParam(m, "drive.on", 1); setParam(m, "drive.type", static_cast<float>(t)); setParam(m, "drive.gain", 5); setParam(m, "quality", static_cast<float>(q));
        m.prepare(kFs, 256, 1);
        Buffer b(1, std::vector<float>(3 * static_cast<size_t>(N)));
        for (size_t i = 0; i < b[0].size(); ++i) b[0][i] = static_cast<float>(0.5 * std::sin(kTwoPi * static_cast<double>((static_cast<long long>(i) * bin) % N) / N));
        render(m, b, 256);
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
        if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    %s q%d %.1f dBc\n", vocalDriveModels()[static_cast<size_t>(t)].name, q, db(alias / top));
        CHECK_MSG(db(alias / top) < limits[q], std::string(vocalDriveModels()[static_cast<size_t>(t)].name) + " quality " + std::to_string(q) + ": " + std::to_string(db(alias / top)));
    }
}


TEST("vocalfx: the robot speaks at its own pitch, the talking synth at the sung one") {
    Singer s(2.0); s.note(0.1, 1.8, 57.4, 0.4, 0, 0.0);
    const auto has = [](const Buffer& b, double note) { double on = 0.0, off = 0.0; for (int h = 3; h < 12; ++h) { on += amplitude(b[0], h * hertz(note), 40000, 38400); off += amplitude(b[0], (h + 0.5) * hertz(note), 40000, 38400); } return db(on / off); };
    CHECK_MSG(has(run(s.audio, { { "robot.on", 1 }, { "robot.type", 1 } }), 45) > 20.0, std::to_string(has(run(s.audio, { { "robot.on", 1 }, { "robot.type", 1 } }), 45)));
    CHECK(has(run(s.audio, { { "robot.on", 1 }, { "robot.type", 1 }, { "robot.pitch", 7 } }), 52) > 20.0);
    CHECK_MSG(has(run(s.audio, { { "robot.on", 1 }, { "robot.type", 4 } }), 57) > 20.0, std::to_string(has(run(s.audio, { { "robot.on", 1 }, { "robot.type", 4 } }), 57)));
    const auto in = phrase();
    for (int t = 0; t < static_cast<int>(RobotType::kCount); ++t) {
        const auto out = run(in, { { "robot.on", 1 }, { "robot.type", static_cast<float>(t) }, { "song.scale", 2 } });
        CHECK_MSG(std::fabs(loudness(out) - loudness(in)) < 5.0, std::to_string(t) + ": " + std::to_string(loudness(out) - loudness(in)) + " dB");
    }
    const auto still = run(Buffer(2, std::vector<float>(48000, 0.0f)), { { "robot.on", 1 } }); CHECK(rms(still[0]) < 1e-9); // no voice, no sound
}

TEST("vocalfx: the doubler adds late copies on both sides, Slap one echo") {
    Buffer click(2, std::vector<float>(24000, 0.0f)); for (int i = 0; i < 48; ++i) for (auto& c : click) c[static_cast<size_t>(4800 + i)] = 0.5f * static_cast<float>(std::sin(kTwoPi * i / 48.0));
    const auto two = minus(run(click, { { "double.on", 1 }, { "double.type", 1 }, { "double.width", 10 }, { "double.loose", 0 } }), click);
    CHECK(rms(two[0], 4800, 5500) < 1e-5); CHECK(rms(two[0], 5700, 6000) > 0.01); CHECK(rms(two[1], 5700, 6000) < 1e-5); CHECK(rms(two[1], 6050, 6400) > 0.01);
    const auto slap = minus(run(click, { { "double.on", 1 }, { "double.type", 3 } }), click);
    CHECK(rms(slap[0], 4900, 9000) < 1e-5); CHECK(rms(slap[0], 9200, 9600) > 0.01);
}

TEST("vocalfx: Duck holds the echoes back while the voice sounds and lets them out after it") {
    Singer s(3.0); s.note(0.1, 1.4, 57.0, 0.4, 0, 0.0);
    for (const char* unit : { "delay", "reverb" }) {
        const std::string on = std::string(unit) + ".on", mix = std::string(unit) + ".mix", duck = std::string(unit) + ".duck";
        const auto wet = [&](float amount) { return minus(run(s.audio, { { on.c_str(), 1 }, { mix.c_str(), 3 }, { duck.c_str(), amount } }), s.audio); };
        const auto open = wet(0), ducked = wet(10);
        CHECK_MSG(db(rms(ducked[0], 36000, 67000) / rms(open[0], 36000, 67000)) < -15.0, unit);
        CHECK_MSG(db(rms(ducked[0], 90000, 100000) / rms(open[0], 90000, 100000)) > -5.0, std::string(unit) + " " + std::to_string(db(rms(ducked[0], 90000, 100000) / rms(open[0], 90000, 100000))));
    }
}

TEST("vocalfx: every voice starts near unity loudness and sounds different") {
    const auto in = phrase();
    std::vector<Buffer> all;
    for (int d = 0; d < kNumVoices; ++d) {
        NightrigVocalFx m; starter(m, d); m.prepare(kFs, 256, 2);
        auto out = in; render(m, out, 256);
        const std::string name = voices()[static_cast<size_t>(d)].name;
        if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    %s %.1f dB\n", name.c_str(), loudness(out) - loudness(in));
        CHECK_MSG(std::fabs(loudness(out) - loudness(in)) < 4.0, name + " " + std::to_string(loudness(out) - loudness(in)) + " dB");
        for (const auto& o : all) CHECK_MSG(loudness(minus(out, o)) > loudness(out) - 20.0, name);
        all.push_back(out);
        NightrigVocalFx again; starter(again, d); again.prepare(kFs, 256, 2); auto second = in; render(again, second, 256);
        CHECK(second == out); // deterministic, noise included
        for (const auto& [id, v] : voices()[static_cast<size_t>(d)].starter) {
            const int i = m.params().indexOf(id);
            CHECK_MSG(i >= 0 && v >= m.params().spec(i).min && v <= m.params().spec(i).max, name + ": " + id);
        }
    }
    NightrigVocalFx a, b; starter(b, 0); // a fresh plugin opens as the first voice
    for (int i = 0; i < a.params().size(); ++i) CHECK_MSG(a.params().get(i) == b.params().get(i), a.params().spec(i).id);
}

TEST("vocalfx: every switch, type and knob change is click-free") {
    struct Change { std::string id; float from, to; const char* on; };
    std::vector<Change> hard, soft;
    for (const char* s : kSwitches) if (std::string(s) != "robot.on") { hard.push_back({ s, 0, 1, nullptr }); hard.push_back({ s, 1, 0, nullptr }); }
    const auto types = [&](const char* id, int count, const char* on) { for (int t = 1; t < count; ++t) hard.push_back({ id, static_cast<float>(t - 1), static_cast<float>(t), on }); };
    types("voice.type", kNumVoices, nullptr); types("drive.type", kNumVocalDrives, "drive.on"); types("double.type", 4, "double.on"); types("speaker.type", 5, "speaker.on"); types("reverb.type", 4, "reverb.on");
    hard.push_back({ "quality", 0, 2, "drive.on" }); hard.push_back({ "quality", 2, 1, "drive.on" });
    for (const char* id : { "voice.chest", "voice.nose", "voice.presence", "voice.air", "voice.width" }) { soft.push_back({ id, 0, 10, nullptr }); soft.push_back({ id, 10, 0, nullptr }); }
    for (const char* id : { "comp.squash", "comp.mix", "comp.level", "comp.speed" }) { soft.push_back({ id, 2, 8, "comp.on" }); soft.push_back({ id, 8, 2, "comp.on" }); }
    soft.push_back({ "clean.lowcut", 20, 400, "clean.on" }); soft.push_back({ "clean.deess", 0, 10, "clean.on" }); soft.push_back({ "clean.gate", -80, -20, "clean.on" });
    soft.push_back({ "tune.shift", 0, 5, "tune.on" }); soft.push_back({ "tune.amount", 0, 10, "tune.on" }); soft.push_back({ "harmony.type", 0, 7, "harmony.on" }); soft.push_back({ "harmony.level", 2, 8, "harmony.on" });
    soft.push_back({ "speaker.size", 1, 9, "speaker.on" }); soft.push_back({ "speaker.dirt", 1, 8, "speaker.on" }); soft.push_back({ "double.level", 0, 10, "double.on" }); soft.push_back({ "double.loose", 0, 10, "double.on" });
    soft.push_back({ "drive.gain", 1, 8, "drive.on" }); soft.push_back({ "delay.duck", 0, 10, "delay.on" }); soft.push_back({ "reverb.duck", 10, 0, "reverb.on" });
    const size_t firstSoft = hard.size();
    hard.insert(hard.end(), soft.begin(), soft.end());
    for (int block : { 64, 2048 }) for (size_t k = 0; k < hard.size(); ++k) {
        const auto& c = hard[k];
        NightrigVocalFx m; neutral(m); setParam(m, "drive.gain", 1); setParam(m, "voice.chest", 7); setParam(m, "voice.presence", 7);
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
            const double d = std::fabs(static_cast<double>(b[0][i]) - 2.0 * static_cast<double>(b[0][i - 1]) + static_cast<double>(b[0][i - 2]));
            if (i < 49100 || i > 68000) steady = std::max(steady, d); else worst = std::max(worst, d);
        }
        // The small speakers remove most of the test tone, so their yardstick is an absolute one (-74 dBFS).
        CHECK_MSG(worst < (k < firstSoft ? 4.0 : 12.0) * steady + (c.id.rfind("speaker", 0) == 0 ? 2e-4 : 2e-5), c.id + " " + std::to_string(c.from) + " to " + std::to_string(c.to) + " block " + std::to_string(block) + ": " + std::to_string(worst) + " vs " + std::to_string(steady));
    }
}

TEST("vocalfx: De-Pop and De-Ess move without a click while their detectors are at work") {
    Buffer hum(2, std::vector<float>(48128)), hiss = hum;
    uint32_t seed = 3; double last = 0.0;
    for (size_t i = 0; i < hum[0].size(); ++i) {
        double v = 0.0; for (int h = 1; h < 40; ++h) v += std::sin(kTwoPi * std::fmod(h * 82.4 * static_cast<double>(i) / kFs, 1.0)) / (h * h);
        hum[0][i] = hum[1][i] = static_cast<float>(0.15 * v);
        seed = seed * 1664525u + 1013904223u; const double x = static_cast<double>(seed >> 8) / 8388608.0 - 1.0;
        hiss[0][i] = hiss[1][i] = static_cast<float>(0.1 * (x - last)); last = x;
    }
    const auto play = [](Buffer b, const char* id, float from, float to) {
        NightrigVocalFx m; neutral(m); setParam(m, "clean.on", 1); setParam(m, "clean.lowcut", 20); setParam(m, "clean.depop", 0); setParam(m, "clean.deess", 0);
        setParam(m, id, from); m.prepare(kFs, 256, 2);
        for (size_t pos = 0; pos < b[0].size(); pos += 256) {
            if (pos == 24064) setParam(m, id, to);
            float* ch[2] = { b[0].data() + pos, b[1].data() + pos };
            ProcessContext ctx; ctx.channels = ch; ctx.numChannels = 2; ctx.numSamples = 256; m.process(ctx);
        }
        return b;
    };
    for (const char* id : { "clean.depop", "clean.deess" }) for (float from : { 0.0f, 10.0f }) {
        const auto& in = std::string(id) == "clean.depop" ? hum : hiss;
        const auto changed = play(in, id, from, 10.0f - from), before = play(in, id, from, from), after = play(in, id, 10.0f - from, 10.0f - from);
        double apart = 0.0, first = 0.0;
        for (size_t i = 24000; i < 24000 + 2400; ++i) apart = std::max(apart, static_cast<double>(std::fabs(after[0][i] - before[0][i])));
        for (size_t i = 24064 + 40; i < 24064 + 40 + 48; ++i) first = std::max(first, static_cast<double>(std::fabs(changed[0][i] - before[0][i])));
        CHECK_MSG(apart > 0.02, std::string(id) + " does something: " + std::to_string(apart));
        CHECK_MSG(first < 0.1 * apart, std::string(id) + " " + std::to_string(first) + " of " + std::to_string(apart)); // 1 ms into a 30 ms ramp
    }
}

TEST("vocalfx: a low voice with a low Formant starts every word without a burst") {
    for (const char* on : { "tune.on", "harmony.on" }) for (float formant : { -12.0f, -9.0f, -7.0f }) {
        float peak = 0.0f;
        for (uint32_t take = 1; take <= 12; ++take) {
            uint32_t seed = take * 7919u;
            const auto random = [&seed] { seed = seed * 1664525u + 1013904223u; return static_cast<double>(seed >> 8) / 16777216.0; };
            NightrigVocalFx m; setParam(m, on, 1); setParam(m, "harmony.type", 4); setParam(m, "tune.formant", formant); setParam(m, "harmony.formant", formant);
            m.prepare(kFs, 240, 2);
            double phase = 0.0;
            for (int word = 0; word < 8; ++word) {
                const double f = 65.0 + 35.0 * random(), shape = random();
                Buffer b(2, std::vector<float>(14400));
                for (size_t i = 0; i < b[0].size(); ++i) {
                    const double t = static_cast<double>(i), env = std::max(0.0, std::min({ 1.0, t / 480.0, (10000.0 - t) / 960.0 }));
                    phase += f / kFs; phase -= std::floor(phase);
                    double v = 0.0; if (env > 0.0) for (int h = 1; h < 25; ++h) v += std::sin(kTwoPi * h * phase + shape * h * h) / h;
                    b[0][i] = b[1][i] = static_cast<float>(0.12 * env * v + 0.0005 * (2.0 * random() - 1.0));
                }
                render(m, b, 240);
                for (float v : b[0]) peak = std::max(peak, std::fabs(v));
            }
        }
        CHECK_MSG(peak < 1.2f, std::string(on) + " formant " + std::to_string(formant) + " peak " + std::to_string(peak));
    }
}

TEST("vocalfx: the result does not depend on the host block size") {
    auto render1 = [](int block) { NightrigVocalFx m; starter(m, 7); setParam(m, "harmony.on", 1); m.prepare(kFs, block, 2); auto b = phrase(1.0); render(m, b, block); return b; };
    const auto reference = render1(32);
    for (int block : { 64, 512, 4096 }) CHECK_MSG(render1(block) == reference, std::to_string(block));
}

TEST("vocalfx: every effect and type renders the same after reset() and prepare() as the first time") {
    Singer s(0.5); s.sing(0.02, 0.45, 0.5, 0, [](double) { return 57.3; });
    NightrigVocalFx names;
    for (const char* on : kSwitches) {
        const std::string type = std::string(on).substr(0, std::string(on).find('.')) + ".type";
        const int index = names.params().indexOf(type);
        const int count = index >= 0 ? static_cast<int>(names.params().spec(index).choices.size()) : 1;
        for (int t = 0; t < count; ++t) {
            NightrigVocalFx m; neutral(m); setParam(m, on, 1); if (index >= 0) setParam(m, type.c_str(), static_cast<float>(t));
            if (std::string(on) == "speaker.on") setParam(m, "speaker.crush", 5);
            auto first = s.audio, second = s.audio, third = s.audio;
            m.prepare(kFs, 256, 2); render(m, first, 256); m.reset(); render(m, second, 256); m.prepare(kFs, 256, 2); render(m, third, 256);
            CHECK_MSG(first == second && first == third, type + " " + std::to_string(t));
        }
    }
}

TEST("vocalfx: an effect fades out the same at buffers of 7 and 256 samples") {
    Singer s(0.6); s.sing(0.02, 0.56, 0.5, 0, [](double) { return 57.3; });
    for (const char* on : kSwitches) {
        const auto fade = [&](size_t block) { // off after 256 * 56 samples, which both block sizes reach
            NightrigVocalFx m; neutral(m); setParam(m, on, 1); m.prepare(kFs, 256, 2);
            auto b = s.audio;
            for (size_t pos = 0; pos + block <= b[0].size(); pos += block) {
                if (pos == 256 * 56) setParam(m, on, 0);
                float* ch[2] = { b[0].data() + pos, b[1].data() + pos };
                ProcessContext ctx; ctx.channels = ch; ctx.numChannels = 2; ctx.numSamples = static_cast<int>(block);
                m.process(ctx);
            }
            return b;
        };
        const auto a = fade(7), b = fade(256);
        // Controls move per chunk, so the two differ a little all the time: the fade must not add to that.
        const auto differ = [&](size_t from) { float w = 0.0f; for (size_t c = 0; c < 2; ++c) for (size_t i = from; i < from + 4096; ++i) w = std::max(w, std::fabs(a[c][i] - b[c][i])); return w; };
        const float before = differ(256 * 56 - 4096), during = differ(256 * 56);
        CHECK_MSG(during <= 1.1f * before + 0.02f, std::string(on) + " before " + std::to_string(before) + " during " + std::to_string(during));
    }
}

TEST("vocalfx: extreme settings, all rates and block sizes stay finite") {
    for (double sr : { 44100.0, 96000.0, 192000.0 }) for (int block : { 16, 777, 8192 }) for (int v = 0; v < 7; ++v) {
        NightrigVocalFx m;
        for (int i = 0; i < m.params().size(); ++i) {
            const auto& s = m.params().spec(i);
            if (s.kind == ParamKind::Choice) m.params().set(i, static_cast<float>(v % static_cast<int>(s.choices.size())));
            else if (s.kind == ParamKind::Float) m.params().set(i, v % 4 == 3 && s.id != "comp.level" && s.id != "drive.level" ? s.min : s.max);
        }
        for (const char* s : kSwitches) setParam(m, s, 1);
        setParam(m, "in.gain", 24); setParam(m, "out.gain", 0); setParam(m, "delay.mix", 5); setParam(m, "chop.mix", 5);
        const int nch = 1 + v % 2;
        m.prepare(sr, block, nch);
        auto b = noise(nch, 16384, 7, 1.0f);
        b[0][100] = std::numeric_limits<float>::quiet_NaN(); b[0][300] = std::numeric_limits<float>::infinity();
        render(m, b, block);
        bool ok = true; for (auto& c : b) for (float x : c) ok &= std::isfinite(x) && std::fabs(x) <= 64.0f;
        CHECK_MSG(ok && rms(b[0]) > 1e-4, "sr " + std::to_string(sr) + " block " + std::to_string(block) + " variant " + std::to_string(v));
    }
}

TEST("vocalfx: changing the sample rate of a used instance equals a fresh one") {
    NightrigVocalFx used; for (const char* s : kSwitches) setParam(used, s, 1);
    for (double sr : { 48000.0, 192000.0, 44100.0, 96000.0 }) {
        NightrigVocalFx fresh; for (const char* s : kSwitches) setParam(fresh, s, 1);
        used.prepare(sr, 256, 2); fresh.prepare(sr, 256, 2);
        auto a = phrase(0.4), b = a; render(used, a, 256); render(fresh, b, 256);
        CHECK_MSG(a == b, std::to_string(sr));
    }
}

TEST("vocalfx: the reported tail covers the ringing effects") {
    NightrigVocalFx m; neutral(m); const double idle = m.tailSeconds(); CHECK(idle < 0.2);
    setParam(m, "reverb.on", 1); setParam(m, "reverb.decay", 4); CHECK_NEAR(m.tailSeconds(), idle + 4.0, 0.01); setParam(m, "reverb.on", 0);
    setParam(m, "delay.on", 1); setParam(m, "delay.sync", 1); setParam(m, "delay.feedback", 5); CHECK(m.tailSeconds() > idle + 4.0);
}

TEST("vocalfx: Tune with nothing to correct returns the voice where it was sung") {
    Singer s(3.0); s.note(0.13, 0.7, 50.0, 0.4, 0, 0.3); s.ess(0.9, 0.1); s.note(1.05, 0.8, 57.0, 0.4, 1, 0.3); s.note(2.0, 0.8, 54.0, 0.4, 2, 0.3);
    const auto out = run(s.audio, { { "tune.on", 1 }, { "tune.amount", 0 } });
    const double apart = loudness(minus(out, s.audio)) - loudness(s.audio);
    if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    %.1f dB\n", apart);
    CHECK_MSG(apart < -15.0, std::to_string(apart));
}

TEST("vocalfx: the tracker is not led astray by a ringing consonant or a doubled period") {
    PitchTracker t; t.prepare(kFs);
    double phase = 0.0, ring = 0.0; int high = 0, low = 0, readings = 0;
    for (int i = 0; i < 96000; ++i) {
        const double f = hertz(56.0), at = i / kFs; phase += f / kFs; ring += 1100.0 / kFs;
        double x = 0.0; for (int h = 1; h <= 8; ++h) x += std::sin(kTwoPi * h * phase) / h;
        if (at > 1.0 && at < 1.08) x = 0.5 * std::sin(kTwoPi * ring);                                     // an h that rings
        if (at > 1.4 && at < 1.45) x *= 1.0 + 0.6 * std::sin(kPi * phase);                                // a creak: every other pulse is weaker
        t.push(0.2 * x, i, {});
        if (i < 9600 || i % 240 != 0) continue;
        const auto& r = t.latest(); if (!r.voiced()) continue;
        ++readings; high += r.note > 60.0 ? 1 : 0; low += at > 1.5 && r.note < 52.0 ? 1 : 0;
    }
    CHECK_MSG(readings > 300 && high == 0 && low == 0, std::to_string(readings) + " " + std::to_string(high) + " " + std::to_string(low));
}

TEST("vocalfx: the default De-Pop takes the force out of a hard plosive") {
    Singer s(2.0); s.pop(0.5, 0.6); s.note(0.56, 1.0, 50.0, 0.15, 0, 0.0);
    const auto out = run(s.audio, { { "clean.on", 1 }, { "clean.lowcut", 20 }, { "clean.deess", 0 }, { "clean.depop", 5 } });
    const double less = db(rms(out[0], 24000, 27000) / rms(s.audio[0], 24000, 27000)), later = db(rms(out[0], 43200, 67200) / rms(s.audio[0], 43200, 67200));
    CHECK_MSG(less < -8.0, std::to_string(less)); CHECK_NEAR(later, 0.0, 0.5);
}

TEST("vocalfx: a voice with one side inverted or on one side only is heard like any other (NR-07)") {
    Singer s(2.0); s.note(0.1, 1.8, 57.35, 0.4, 0, 0.0);
    auto inverted = s.audio, single = s.audio;
    for (float& x : inverted[1]) x = -x;
    for (float& x : single[0]) x = 0.0f;
    const Settings tune = { { "tune.on", 1 }, { "tune.amount", 10 }, { "tune.speed", 10 } }, choir = { { "harmony.on", 1 }, { "harmony.type", 3 }, { "harmony.spread", 0 } };
    CHECK_NEAR(pitchNear(run(inverted, tune)[0], 57.2, 40000, 19200), 57.0, 0.03); CHECK_NEAR(pitchNear(run(single, tune)[1], 57.2, 40000, 19200), 57.0, 0.03);
    const double usual = loudness(minus(run(s.audio, choir), s.audio));
    CHECK_NEAR(loudness(minus(run(inverted, choir), inverted)), usual, 1.0); CHECK_NEAR(loudness(minus(run(single, choir), single)), usual - 6.0, 1.0);
}

TEST("vocalfx: Duck closes with the voice, not before it, also when Tune delays the voice") {
    Singer s(3.0); s.note(0.1, 0.5, 57.0, 0.4, 0, 0.0); s.note(1.1, 1.5, 57.0, 0.4, 0, 0.0);
    const auto ringing = [&](float tune, float duck) { // the echo of the first note under the start of the second
        const Settings x = { { "tune.on", tune }, { "tune.amount", 0 }, { "delay.on", 1 }, { "delay.sync", 0 }, { "delay.time", 700 }, { "delay.feedback", 0 }, { "delay.mix", 8 }, { "delay.duck", duck } };
        return minus(run(s.audio, x), run(s.audio, { { "tune.on", tune }, { "tune.amount", 0 } }));
    };
    const auto reduction = [&](float tune) {
        const auto open = ringing(tune, 0), ducked = ringing(tune, 10);
        const auto a = static_cast<size_t>(1.105 * kFs), b = static_cast<size_t>(1.125 * kFs);
        return db(rms(ducked[0], a, b) / rms(open[0], a, b));
    };
    const double plain = reduction(0), tuned = reduction(1);
    if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    %.1f dB, with Tune %.1f dB\n", plain, tuned);
    CHECK_MSG(std::fabs(tuned - plain) < 1.0, std::to_string(plain) + " " + std::to_string(tuned));
}

TEST("params: vocal fx ids match the golden list") {
    NightrigVocalFx m;
    const std::string path = std::string(NIGHTRIG_GOLDEN_DIR) + "/vocalfx_param_ids.txt";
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

TEST("state: vocal fx round trip, stored state and factory presets for every voice") {
    NightrigVocalFx a, b; starter(a, 7); setParam(a, "tune.shift", -5); setParam(a, "robot.pitch", 7);
    CHECK(b.loadState(a.saveState()).ok);
    for (int i = 0; i < a.params().size(); ++i) CHECK(a.params().get(i) == b.params().get(i));
    std::ifstream f(std::string(NIGHTRIG_GOLDEN_DIR) + "/vocalfx_state_v1.nrstate"); REQUIRE(f.good());
    std::stringstream text; text << f.rdbuf();
    NightrigVocalFx c; CHECK(c.loadState(text.str()).ok);
    CHECK(c.params().getInt(c.params().indexOf("voice.type")) == 7); CHECK(c.params().get(c.params().indexOf("tune.shift")) == -5.0f);
    std::array<int, kNumVoices> seen{};
    for (const auto& e : std::filesystem::directory_iterator(std::string(NIGHTRIG_PRESET_DIR) + "/vocalfx")) {
        if (e.path().extension() != ".nrpreset") continue;
        std::ifstream p(e.path()); std::stringstream s; s << p.rdbuf();
        NightrigVocalFx m; auto r = m.loadState(s.str());
        CHECK_MSG(r.ok && !r.meta["name"].empty(), e.path().string());
        ++seen[static_cast<size_t>(m.params().getInt(m.params().indexOf("voice.type")))];
        const auto in = phrase(); auto out = in; m.prepare(kFs, 256, 2); render(m, out, 256);
        CHECK_MSG(std::fabs(loudness(out) - loudness(in)) < 6.0, e.path().filename().string() + " " + std::to_string(loudness(out) - loudness(in)));
    }
    for (int n : seen) CHECK(n >= 1);
}

TEST("golden: vocal fx reference renders match stored fingerprints") {
    std::map<std::string, std::vector<double>> now;
    const auto in = phrase(1.0);
    auto add = [&](const std::string& name, int drum, std::initializer_list<std::pair<const char*, float>> settings) {
        NightrigVocalFx m; starter(m, drum); for (const auto& [id, v] : settings) setParam(m, id, v);
        m.prepare(kFs, 512, 2); auto b = in; render(m, b, 512);
        for (auto& ch : b) for (size_t w = 0; w + 2048 <= ch.size(); w += 2048) now[name].push_back(rms(ch, w, w + 2048));
    };
    for (int d = 0; d < kNumVoices; ++d) add("voice" + std::to_string(d), d, {});
    for (int t = 0; t < kNumVocalDrives; ++t) add("drive" + std::to_string(t), 0, { { "drive.on", 1 }, { "drive.type", static_cast<float>(t) }, { "drive.gain", 6 } });
    for (int t = 0; t < static_cast<int>(HarmonyType::kCount); ++t) add("harmony" + std::to_string(t), 0, { { "harmony.on", 1 }, { "harmony.type", static_cast<float>(t) }, { "song.scale", static_cast<float>(t % 4) } });
    for (int t = 0; t < static_cast<int>(RobotType::kCount); ++t) add("robot" + std::to_string(t), 0, { { "robot.on", 1 }, { "robot.type", static_cast<float>(t) } });
    for (int t = 0; t < 4; ++t) add("double" + std::to_string(t), 0, { { "double.on", 1 }, { "double.type", static_cast<float>(t) } });
    for (int t = 0; t < 5; ++t) add("speaker" + std::to_string(t), 0, { { "speaker.on", 1 }, { "speaker.type", static_cast<float>(t) }, { "speaker.crush", static_cast<float>(2 * t) } });
    add("tune", 0, { { "tune.on", 1 }, { "tune.shift", 3 }, { "tune.formant", -2 }, { "song.scale", 1 } });
    checkFingerprints(std::string(NIGHTRIG_GOLDEN_DIR) + "/vocalfx_render_fingerprints.txt", "Nightrig Vocal FX", now);
}
