// Nightrig Keys FX: keyboard voices, keyboard drives, rotary speaker and the whole chain.
#include "TestFramework.h"
#include "TestUtil.h"
#include "GoldenUtil.h"
#include "nightrig/core/FFT.h"
#include "nightrig/keysfx/NightrigKeysFx.h"

#include <complex>
#include <filesystem>
#include <limits>

using namespace nightrig;
using namespace nrtest;
using namespace nightrig::keysfx;
using namespace nightrig::pedals;

static constexpr double kFs = 48000.0;
static const char* const kSwitches[] = { "comp.on", "wah.on", "drive.on", "mod.on", "rotary.on", "delay.on", "reverb.on", "layer.on", "lofi.on", "chop.on" };

static void neutral(NightrigKeysFx& m) {
    for (const char* s : kSwitches) setParam(m, s, 0);
    for (int k = 0; k < kNumVoiceKnobs; ++k) setParam(m, NightrigKeysFx::voiceKnobId(k), k == 3 ? 0.0f : 5.0f);
}
static void starter(NightrigKeysFx& m, int keyboard) { for (const auto& [id, v] : NightrigKeysFx::starterSettings(keyboard)) setParam(m, id.c_str(), v); }

/** Decaying three-note chords, low notes to the left; peak about -10 dBFS. */
static Buffer chords(double seconds) {
    Buffer b(2, std::vector<float>(static_cast<size_t>(kFs * seconds)));
    const double f[] = { 130.81, 220.0, 329.63 };
    for (size_t i = 0; i < b[0].size(); ++i) {
        const double t = std::fmod(static_cast<double>(i) / kFs, 0.5);
        const double env = 0.1 * std::min(1.0, 500.0 * t) * std::min(1.0, 200.0 * (0.5 - t));
        double l = 0.0, r = 0.0;
        for (int k = 0; k < 3; ++k) for (int h = 1; h <= 6; ++h) {
            const double v = env * std::exp(-2.0 * h * t) / h * std::sin(kTwoPi * f[k] * h * t);
            l += v * (0.8 - 0.3 * k); r += v * (0.2 + 0.3 * k);
        }
        b[0][i] = static_cast<float>(l); b[1][i] = static_cast<float>(r);
    }
    return b;
}
static double loudness(const Buffer& b) { return 10.0 * std::log10(std::pow(rms(b[0]), 2) + std::pow(rms(b[1]), 2) + 1e-30); }
static Buffer minus(Buffer a, const Buffer& b) { for (size_t c = 0; c < a.size(); ++c) for (size_t i = 0; i < a[c].size(); ++i) a[c][i] -= b[c][i]; return a; }
static double amplitude(const std::vector<float>& x, double f, size_t from, size_t count) {
    std::complex<double> s;
    for (size_t i = 0; i < count; ++i) s += static_cast<double>(x[from + i]) * (0.5 - 0.5 * std::cos(kTwoPi * static_cast<double>(i) / static_cast<double>(count))) * std::polar(1.0, -kTwoPi * f * static_cast<double>(i) / kFs);
    return 4.0 * std::abs(s) / static_cast<double>(count);
}
static void runRotary(RotarySpeaker& r, Buffer& b, bool on, const RotarySpeaker::Settings& s) {
    for (size_t p = 0; p < b[0].size(); p += 32) {
        float* ch[2] = { b[0].data() + p, b.size() > 1 ? b[1].data() + p : nullptr };
        r.process(ch, static_cast<int>(b.size()), static_cast<int>(std::min<size_t>(32, b[0].size() - p)), on, s);
    }
}

TEST("keysfx: with everything off the track passes bit-identically, only delayed") {
    for (int nch : { 1, 2 }) for (int k = 0; k < kNumKeyboards; ++k) for (int q = 0; q < 3; ++q) {
        NightrigKeysFx m; neutral(m); setParam(m, "keys.type", static_cast<float>(k)); setParam(m, "quality", static_cast<float>(q));
        m.prepare(kFs, 256, nch);
        const auto in = noise(nch, 8192, 3); auto out = in; render(m, out, 256);
        const auto lat = static_cast<size_t>(m.latencySamples());
        bool same = true;
        for (size_t c = 0; c < in.size(); ++c) for (size_t i = lat; i < in[c].size(); ++i) same &= out[c][i] == in[c][i - lat];
        CHECK_MSG(same, std::string(keyboards()[static_cast<size_t>(k)].name) + " quality " + std::to_string(q));
    }
}

TEST("keysfx: bypass and delta line up with the wet path; latency is the same in every quality") {
    int latency = -1;
    for (int q = 0; q < 3; ++q) {
        NightrigKeysFx m; setParam(m, "quality", static_cast<float>(q)); setParam(m, "bypass", 1); m.prepare(kFs, 256, 2);
        if (latency < 0) latency = m.latencySamples();
        CHECK(m.latencySamples() == latency);
        const auto in = chords(0.5); auto out = in; render(m, out, 256);
        bool same = true; for (size_t i = static_cast<size_t>(latency); i < in[0].size(); ++i) same &= out[0][i] == in[0][i - static_cast<size_t>(latency)];
        CHECK(same);
        // The oversampled path itself: a gentle drive must arrive in step with the direct sound.
        auto peakAt = [&](bool drive) {
            NightrigKeysFx d; neutral(d); setParam(d, "quality", static_cast<float>(q)); setParam(d, "drive.on", drive); setParam(d, "drive.gain", 0); setParam(d, "drive.tone", 10); d.prepare(kFs, 256, 1);
            Buffer b(1, std::vector<float>(4096)); for (int i = -24; i <= 24; ++i) b[0][static_cast<size_t>(1000 + i)] = static_cast<float>(0.01 * (0.5 + 0.5 * std::cos(kPi * i / 24.0)));
            render(d, b, 256); size_t p = 0; for (size_t i = 0; i < b[0].size(); ++i) if (b[0][i] > b[0][p]) p = i; return static_cast<int>(p);
        };
        CHECK_MSG(std::abs(peakAt(true) - peakAt(false)) <= 1, std::to_string(peakAt(true)) + " vs " + std::to_string(peakAt(false)));
        NightrigKeysFx n; neutral(n); setParam(n, "quality", static_cast<float>(q)); setParam(n, "delta", 1); n.prepare(kFs, 256, 2);
        auto b = chords(0.5); render(n, b, 256); CHECK(rms(b[0]) < 1e-9);
    }
}

TEST("keysfx: every keyboard starts near unity loudness and sounds different") {
    const auto in = chords(3.0);
    std::vector<Buffer> all;
    for (int k = 0; k < kNumKeyboards; ++k) {
        NightrigKeysFx m; starter(m, k); m.prepare(kFs, 256, 2);
        auto out = in; render(m, out, 256);
        const std::string name = keyboards()[static_cast<size_t>(k)].name;
        CHECK_MSG(std::fabs(loudness(out) - loudness(in)) < 3.0, name + " " + std::to_string(loudness(out) - loudness(in)) + " dB");
        for (const auto& o : all) CHECK_MSG(loudness(minus(out, o)) > loudness(out) - 20.0, name);
        all.push_back(out);
        NightrigKeysFx again; starter(again, k); again.prepare(kFs, 256, 2); auto second = in; render(again, second, 256);
        CHECK(second == out); // deterministic
        for (const auto& [id, v] : keyboards()[static_cast<size_t>(k)].starter) { (void) v; CHECK_MSG(m.params().indexOf(id) >= 0, name + ": " + id); }
    }
    NightrigKeysFx a, b; starter(b, 0); // a fresh plugin opens as the first keyboard
    for (int i = 0; i < a.params().size(); ++i) CHECK_MSG(a.params().get(i) == b.params().get(i), a.params().spec(i).id);
}

TEST("keysfx: sympathetic strings ring at the played pitch, follow their decay and die when turned down") {
    for (double f : { 65.406, 261.63, 440.0 }) {
        SympatheticStrings s; s.prepare(kFs); s.reset();
        std::vector<double> x(96000, 0.0);
        for (size_t i = 0; i < 24000; ++i) x[i] = 0.3 * std::sin(kTwoPi * f * static_cast<double>(i) / kFs);
        for (size_t p = 0; p < x.size(); p += 32) { double* ch[2] = { &x[p], nullptr }; s.process(ch, 1, 32, 0, 1.0); }
        const std::vector<float> y(x.begin(), x.end());
        const double on = amplitude(y, f, 26400, 24000);
        CHECK_MSG(on > 0.004, std::to_string(f) + ": " + std::to_string(on));
        if (f > 200.0) for (double off : { 0.97, 1.03 }) CHECK_MSG(amplitude(y, f * off, 26400, 24000) < 0.35 * on, std::to_string(f));
        const double fall = db(rms(y, 26400, 31200) / rms(y, 74400, 79200)); // one second apart; RT60 3.2 s, neighbouring strings beat
        CHECK_MSG(fall > 8.0 && fall < 40.0, std::to_string(f) + ": " + std::to_string(fall));
    }
    SympatheticStrings s; s.prepare(kFs); s.reset();
    std::vector<double> x(96000, 0.0); x[0] = 1.0;
    for (size_t p = 0; p < x.size(); p += 32) { double* ch[2] = { &x[p], nullptr }; s.process(ch, 1, 32, 0, p < 24000 ? 1.0 : 0.0); }
    CHECK(!s.active());
    CHECK(rms(std::vector<float>(x.begin() + 28800, x.end())) < 1e-12);
}

TEST("keysfx: the attack knob shapes onsets and leaves held notes alone") {
    auto run = [](float attack, double f) {
        NightrigKeysFx m; neutral(m); setParam(m, "voice.attack", attack); m.prepare(kFs, 256, 1);
        Buffer b(1, std::vector<float>(72000, 0.0f));
        for (size_t i = 24000; i < 72000; ++i) b[0][i] = static_cast<float>(0.2 * std::sin(kTwoPi * f * static_cast<double>(i - 24000) / kFs));
        render(m, b, 256); return b;
    };
    for (double f : { 220.0, 2500.0 }) {
        const auto flat = run(5, f), hard = run(10, f), soft = run(0, f);
        CHECK_NEAR(db(rms(hard[0], 48000) / rms(flat[0], 48000)), 0.0, 0.05);
        CHECK_NEAR(db(rms(soft[0], 48000) / rms(flat[0], 48000)), 0.0, 0.05);
        if (f > 1000.0) {
            CHECK(db(rms(hard[0], 24100, 24600) / rms(flat[0], 24100, 24600)) > 3.0);
            CHECK(db(rms(soft[0], 24100, 24600) / rms(flat[0], 24100, 24600)) < -3.0);
        }
        const double h1 = amplitude(hard[0], f, 48000, 19200), h2 = amplitude(hard[0], 2 * f, 48000, 19200);
        CHECK_MSG(h2 < 0.001 * h1, std::to_string(db(h2 / h1))); // no ripple distortion on held notes
    }
}

TEST("keysfx: drives keep their loudness over the Drive range and distort more with it") {
    const auto in = chords(2.0);
    const auto harmonics = [](int type, float gain) {
        NightrigKeysFx m; neutral(m); setParam(m, "drive.on", 1); setParam(m, "drive.type", static_cast<float>(type)); setParam(m, "drive.gain", gain); m.prepare(kFs, 256, 1);
        auto b = sine(1, 48000, 220, kFs, 0.1f); render(m, b, 256);
        double sum = 0.0; for (int h = 2; h < 12; ++h) sum += std::pow(amplitude(b[0], 220.0 * h, 24000, 24000), 2);
        return std::sqrt(sum) / amplitude(b[0], 220.0, 24000, 24000);
    };
    for (int t = 0; t < kNumKeyDrives; ++t) {
        const std::string name = keyDriveModels()[static_cast<size_t>(t)].name;
        for (float gain : { 1.0f, 5.0f, 9.0f }) {
            NightrigKeysFx m; neutral(m); setParam(m, "drive.on", 1); setParam(m, "drive.type", static_cast<float>(t)); setParam(m, "drive.gain", gain); m.prepare(kFs, 256, 2);
            auto b = in; render(m, b, 256);
            CHECK_MSG(std::fabs(loudness(b) - loudness(in)) < 3.0, name + " at " + std::to_string(gain) + ": " + std::to_string(loudness(b) - loudness(in)) + " dB");
        }
        CHECK_MSG(harmonics(t, 9) > 1.5 * harmonics(t, 1), name);
    }
    CHECK(harmonics(0, 2) < 0.03);  // warmth stays gentle
    CHECK(harmonics(3, 8) > 0.2);   // grit does not
}

TEST("keysfx: drive aliasing stays inside the budget (docs/dsp/nightrig-keysfx.md)") {
    const int N = 16384, bin = static_cast<int>(1000.0 * N / kFs) | 1;
    FFT fft; fft.prepare(N);
    const double limits[] = { -60.0, -80.0, -100.0 };
    for (int t = 0; t < kNumKeyDrives; ++t) for (int q = 0; q < 3; ++q) {
        NightrigKeysFx m; neutral(m); setParam(m, "drive.on", 1); setParam(m, "drive.type", static_cast<float>(t)); setParam(m, "drive.gain", 5); setParam(m, "quality", static_cast<float>(q));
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
        double alias = 0.0, peak = 0.0;
        for (int k = 10; k < static_cast<int>(20000.0 * N / kFs); ++k) {
            int r = k % bin; r = std::min(r, bin - r);
            const double v = static_cast<double>(std::abs(w[static_cast<size_t>(k)]));
            if (r > 4) alias = std::max(alias, v); else peak = std::max(peak, v);
        }
        if (std::getenv("NIGHTRIG_PRINT") != nullptr) std::printf("    %s q%d %.1f dBc\n", keyDriveModels()[static_cast<size_t>(t)].name, q, db(alias / peak));
        CHECK_MSG(db(alias / peak) < limits[q], std::string(keyDriveModels()[static_cast<size_t>(t)].name) + " quality " + std::to_string(q) + ": " + std::to_string(db(alias / peak)));
    }
}

TEST("keysfx: rotary speaker moves pitch, level and stereo at the rotor speed") {
    RotarySpeaker::Settings s; s.speed = RotarySpeed::Fast;
    RotarySpeaker r; r.prepare(kFs); r.reset(true, s.speed);
    auto b = sine(2, 96000, 3000, kFs, 0.3f); runRotary(r, b, true, s);
    // Instantaneous frequency by quadrature demodulation, averaged over 5 ms.
    std::vector<double> hz, level;
    std::complex<double> before;
    for (size_t p = 48000; p + 240 <= 96000; p += 240) {
        std::complex<double> z; for (size_t i = p; i < p + 240; ++i) z += static_cast<double>(b[0][i]) * std::polar(1.0, -kTwoPi * 3000.0 * static_cast<double>(i) / kFs);
        if (p > 48000) hz.push_back(std::arg(z * std::conj(before)) / kTwoPi / 0.005);
        level.push_back(std::abs(z)); before = z;
    }
    const auto [lo, hi] = std::minmax_element(hz.begin(), hz.end());
    // Rim speed 2 pi * 0.18 m * 6.7 Hz = 7.6 m/s, so up to 66 Hz of Doppler shift at 3 kHz.
    CHECK_MSG(*hi > 40.0 && *hi < 75.0 && *lo < -40.0 && *lo > -75.0, std::to_string(*lo) + " .. " + std::to_string(*hi));
    const auto [soft, loud] = std::minmax_element(level.begin(), level.end());
    CHECK(db(*loud / *soft) > 6.0);
    CHECK(rms(minus(b, { b[1], b[0] })[0], 48000) > 0.3 * rms(b[0], 48000)); // a mono source becomes wide
    s.spread = 0.0; RotarySpeaker narrow; narrow.prepare(kFs); narrow.reset(true, s.speed);
    auto m = sine(2, 48000, 3000, kFs, 0.3f); runRotary(narrow, m, true, s); CHECK(m[0] == m[1]);
}

TEST("keysfx: rotary speed changes ramp like a motor and the brake stops the rotors") {
    RotarySpeaker::Settings s; RotarySpeaker r; r.prepare(kFs); r.reset(true, s.speed);
    auto run = [&](double seconds) { Buffer b(2, std::vector<float>(static_cast<size_t>(kFs * seconds), 0.0f)); runRotary(r, b, true, s); };
    run(0.5); CHECK_NEAR(r.hornSpeed(), 0.8, 1e-6);
    s.speed = RotarySpeed::Fast; run(0.2); CHECK(r.hornSpeed() > 2.0); CHECK(r.hornSpeed() < 5.0);
    run(3.0); CHECK_NEAR(r.hornSpeed(), 6.7, 0.05);
    s.speed = RotarySpeed::Brake; run(6.0); CHECK(r.hornSpeed() < 0.001);
    const double parked = r.hornAngle(); run(1.0); CHECK_NEAR(r.hornAngle(), parked, 1e-3);
}

TEST("keysfx: stereo tremolo swings between the sides, scanner moves the pitch") {
    auto run = [](ModType type, double mix) {
        Modulation m; m.prepare(kFs); m.reset(true, static_cast<int>(type));
        auto b = sine(2, 48000, 1000, kFs, 0.3f);
        for (size_t p = 0; p < 48000; p += 32) { float* ch[2] = { b[0].data() + p, b[1].data() + p }; m.process(ch, 2, 32, true, static_cast<int>(type), 4.0, 1.0, mix); }
        return b;
    };
    const auto pan = run(ModType::StereoTremolo, 1.0);
    double opposite = 0.0; int count = 0;
    for (size_t p = 0; p + 480 <= 48000; p += 480, ++count) opposite += (rms(pan[0], p, p + 480) - 0.106) * (rms(pan[1], p, p + 480) - 0.106);
    CHECK_MSG(opposite / count < -0.003, std::to_string(opposite / count));
    const auto trem = run(ModType::Tremolo, 1.0); CHECK(trem[0] == trem[1]);
    const auto vib = run(ModType::ScannerVibrato, 1.0); CHECK(vib[0] == vib[1]);
    CHECK(amplitude(vib[0], 1004.0, 24000, 24000) > 0.03); // vibrato sidebands
    CHECK_NEAR(db(rms(vib[0], 24000) / 0.2121), 0.0, 0.3);  // pitch only, no level change
}

/** Runs one effect in blocks of 32. */
template <typename F> static void inChunks(Buffer& b, F&& f) {
    for (size_t p = 0; p < b[0].size(); p += 32) {
        float* ch[2] = { b[0].data() + p, b.size() > 1 ? b[1].data() + p : nullptr };
        f(ch, static_cast<int>(b.size()), static_cast<int>(std::min<size_t>(32, b[0].size() - p)), p);
    }
}
/** Notes with six overtones and a short attack, as a piano or synth would send them. */
static std::vector<float> notes(const std::vector<int>& midi, double seconds, double length, double level = 0.1) {
    std::vector<float> x(static_cast<size_t>(kFs * seconds));
    for (size_t i = 0; i < x.size(); ++i) {
        const double t = static_cast<double>(i) / kFs, env = level * std::min(1.0, 300.0 * t) * std::clamp((length - t) * 50.0, 0.0, 1.0);
        double y = 0.0;
        for (int m : midi) for (int h = 1; h <= 6; ++h) y += std::exp(-0.4 * h * t) / (h * h) * std::sin(kTwoPi * 440.0 * std::pow(2.0, (m - 69) / 12.0) * h * t + h);
        x[i] = static_cast<float>(env * y);
    }
    return x;
}
static Buffer runLayer(NoteLayer& l, const std::vector<float>& x, LayerType type, double swell, double release, int nch = 2) {
    Buffer out(static_cast<size_t>(nch), std::vector<float>(x.size(), 0.0f));
    inChunks(out, [&](float* const* ch, int c, int n, size_t p) {
        double key[32]; for (int i = 0; i < n; ++i) key[i] = x[p + static_cast<size_t>(i)];
        l.process(key, ch, c, n, true, static_cast<int>(type), swell, release, 0.5, 0.5);
    });
    return out;
}

TEST("keysfx: the layer plays the notes of a chord and nothing foreign to it") {
    const std::vector<std::vector<int>> chordsPlayed = { { 57 }, { 45, 57, 60, 64 }, { 41, 53, 57, 60, 65 }, { 36, 48, 55 }, { 60, 62, 64, 67 }, { 72, 76, 79, 84 }, { 50, 57, 62, 65, 69 } };
    for (double sr : { 48000.0, 96000.0 }) for (const auto& chord : chordsPlayed) for (double level : { 0.02, 0.15 }) {
        NoteLayer l; l.prepare(sr); l.reset(true, 0);
        auto x = notes(chord, 0.5, 9.0, level);
        if (sr > kFs) { std::vector<float> twice; for (size_t i = 0; i < x.size(); ++i) { twice.push_back(x[i]); twice.push_back(i + 1 < x.size() ? 0.5f * (x[i] + x[i + 1]) : x[i]); } x = twice; }
        runLayer(l, x, LayerType::Strings, 0.0, 0.2);
        double loudest = 0.0; for (int m = 36; m <= 96; ++m) loudest = std::max(loudest, l.noteLevel(m));
        std::string text = std::to_string(chord[0]) + " (" + std::to_string(chord.size()) + " notes) at " + std::to_string(level) + ":";
        bool all = true, clean = true;
        for (int m = 36; m <= 96; ++m) {
            const bool played = std::find(chord.begin(), chord.end(), m) != chord.end();
            bool overtone = false; for (int c : chord) for (int up : { 12, 19, 24, 31 }) overtone |= m == c + up; // octaves and fifths may shine through
            if (played) all &= l.noteLevel(m) > 0.2 * loudest;
            else if (!overtone) clean &= l.noteLevel(m) < 0.1 * loudest;
            if (l.noteLevel(m) > 0.02 * loudest) text += " " + std::to_string(m);
        }
        CHECK_MSG(all && clean, text);
    }
}

TEST("keysfx: the layer is in tune, swells, lets go and stays silent without playing") {
    for (int t = 0; t < static_cast<int>(LayerType::kCount); ++t) {
        const auto type = static_cast<LayerType>(t);
        const double f = 220.0 * (type == LayerType::HighStrings || type == LayerType::Chip ? 2.0 : 1.0);
        NoteLayer l; l.prepare(kFs); l.reset(true, t);
        const auto y = runLayer(l, notes({ 57 }, 4.0, 2.0), type, 0.0, 0.0, 1);
        CHECK_MSG(amplitude(y[0], f, 24000, 24000) > 8.0 * amplitude(y[0], f * 1.03, 24000, 24000), std::to_string(t));
        CHECK_MSG(rms(y[0], 24000, 48000) > 0.005, std::to_string(t));
        CHECK_MSG(rms(y[0], 144000) < 1e-5 && !l.ringing(), std::to_string(t) + " " + std::to_string(rms(y[0], 144000)));
        NoteLayer slow; slow.prepare(kFs); slow.reset(true, t);
        const auto s = runLayer(slow, notes({ 57 }, 4.0, 2.0), type, 0.8, 1.0, 1);
        CHECK(rms(s[0], 4800, 9600) < 0.4 * rms(y[0], 4800, 9600));  // comes up slowly
        CHECK(rms(s[0], 110000, 120000) > 0.1 * rms(s[0], 80000, 90000)); // and rings on
        NoteLayer quiet; quiet.prepare(kFs); quiet.reset(true, t);
        const auto z = runLayer(quiet, std::vector<float>(48000, 0.0f), type, 0.0, 0.5);
        CHECK(rms(z[0]) == 0.0);
    }
}

TEST("keysfx: the layer can replace the instrument, and the bell rings off the harmonics") {
    NightrigKeysFx m; neutral(m); setParam(m, "layer.on", 1); setParam(m, "layer.level", 0); setParam(m, "layer.direct", 0); m.prepare(kFs, 256, 2);
    auto b = chords(1.0); render(m, b, 256); CHECK(rms(b[0]) < 1e-9);
    setParam(m, "layer.on", 0); // the instrument returns
    auto c = chords(1.0); render(m, c, 256); CHECK_NEAR(loudness(c) - loudness(chords(1.0)), 0.0, 0.5);
    NoteLayer l; l.prepare(kFs); l.reset(true, static_cast<int>(LayerType::Bell));
    const auto y = runLayer(l, notes({ 60 }, 2.0, 2.0), LayerType::Bell, 0.0, 0.2, 1);
    const double f = 261.626;
    CHECK(amplitude(y[0], 2.951 * f, 48000, 24000) > 4.0 * amplitude(y[0], 3.0 * f, 48000, 24000));
    CHECK(amplitude(y[0], f, 48000, 24000) > 2.0 * amplitude(y[0], 2.951 * f, 48000, 24000));
}

TEST("keysfx: lo-fi holds samples and rounds to the chosen number of levels") {
    LoFi l; l.prepare(kFs); l.reset(true);
    Buffer b(1, std::vector<float>(4800)); for (size_t i = 0; i < 4800; ++i) b[0][i] = static_cast<float>(0.9 * std::sin(kTwoPi * 50.0 * static_cast<double>(i) / kFs));
    inChunks(b, [&](float* const* ch, int c, int n, size_t) { l.process(ch, c, n, true, 4.0, 12000.0, 1.0); });
    bool grid = true; int changes = 0;
    for (size_t i = 0; i < 4800; ++i) { const double v = 8.0 * b[0][i]; grid &= std::fabs(v - std::round(v)) < 1e-5; if (i > 0 && b[0][i] > b[0][i - 1] + 1e-6f) { ++changes; grid &= i % 4 == 3; } }
    CHECK(grid); CHECK(changes > 30);
}

static Buffer chop(Chopper& c, Buffer b, ChopType type, double beats, double shape, double bpm, double start, bool playing) {
    inChunks(b, [&](float* const* ch, int nch, int n, size_t p) {
        c.process(ch, nch, n, true, static_cast<int>(type), beats, shape, 1.0, { bpm, start + static_cast<double>(p) * bpm / (60.0 * kFs), playing });
    });
    return b;
}

TEST("keysfx: chop cuts, reverses, repeats and scratches on the beat of the host") {
    const auto fresh = [](ChopType t) { Chopper c; c.prepare(kFs); c.reset(true, static_cast<int>(t)); return c; };
    Buffer flat(2, std::vector<float>(96000, 0.5f)), ramp(1, std::vector<float>(96000));
    for (size_t i = 0; i < 96000; ++i) ramp[0][i] = static_cast<float>(i) * 1e-5f;
    // 100 bpm: a quarter is 28800 samples. The song starts in the middle of a beat.
    auto c = fresh(ChopType::Pulse); auto y = chop(c, flat, ChopType::Pulse, 1.0, 1.0, 100.0, 0.5, true);
    CHECK(y[0] == y[1]);
    CHECK_NEAR(y[0][14400 + 4000], 0.5, 1e-6); CHECK_NEAR(y[0][14400 + 25000], 0.0, 1e-6); CHECK_NEAR(y[0][14400 + 28800 + 4000], 0.5, 1e-6); CHECK_NEAR(y[0][13000], 0.0, 1e-6);
    c = fresh(ChopType::Reverse); y = chop(c, ramp, ChopType::Reverse, 1.0, 0.0, 100.0, 0.0, true);
    for (int k : { 1000, 14000, 27000 }) CHECK_MSG(std::abs(y[0][static_cast<size_t>(28800 + k)] - 1e-5f * static_cast<float>(28799 - k)) < 2.5e-5f, std::to_string(k)); // the first beat, backwards
    c = fresh(ChopType::Stutter); y = chop(c, ramp, ChopType::Stutter, 1.0, 1.0 / 3.0, 100.0, 0.0, true); // four times
    for (int r = 0; r < 4; ++r) CHECK_NEAR(y[0][static_cast<size_t>(28800 + r * 7200 + 3000)], 0.318, 1e-4);
    c = fresh(ChopType::Scratch); y = chop(c, ramp, ChopType::Scratch, 1.0, 1.0, 100.0, 0.0, true);
    int back = 0; for (size_t i = 28801; i < 57600; ++i) back += y[0][i] < y[0][i - 1] ? 1 : 0;
    CHECK_MSG(back > 4000 && back < 14400, std::to_string(back)); // the record runs backwards for part of the beat
    CHECK_NEAR(y[0][57600], 0.576, 2e-4);                        // and has caught up at the end of it
    // No host tempo: 120 bpm from the first sample.
    c = fresh(ChopType::Pulse); y = chop(c, flat, ChopType::Pulse, 1.0, 1.0, 0.0, 0.0, false);
    CHECK_NEAR(y[0][24000 + 3000], 0.5, 1e-6); CHECK_NEAR(y[0][24000 + 21000], 0.0, 1e-6);
}

TEST("keysfx: chop stays click-free and audible through jumps, loops and tempo changes") {
    // Each case gives the host's tempo and position for a block; the signal is a held low tone.
    enum Case { Steady, Jump, JumpBack, LoopInsideSlice, Faster, Slower, StepUp, StartLate, Slow, kCases };
    std::map<double, double> steadyAt;
    for (int type = 0; type < 4; ++type) for (int kase = 0; kase < kCases; ++kase) for (const auto& [fs, block] : std::initializer_list<std::pair<double, int>>{ { 48000.0, 64 }, { 48000.0, 512 }, { 96000.0, 512 } }) {
        NightrigKeysFx m; neutral(m); setParam(m, "chop.on", 1); setParam(m, "chop.type", static_cast<float>(type)); setParam(m, "chop.rate", kase == LoopInsideSlice ? 0.0f : 2.0f);
        m.prepare(fs, block, 2);
        auto b = sine(2, 384000, 110, fs, 0.05f);
        for (auto& c : b) for (size_t i = 0; i < 4800; ++i) c[i] *= static_cast<float>(i) / 4800.0f; // Reverse and Stutter replay the start too
        double beat = kase == LoopInsideSlice ? 1.0 : 0.0; bool jumped = false;
        for (int pos = 0; pos < 384000; pos += block) {
            const double t = pos / fs;
            double bpm = 120.0; bool playing = true;
            if (kase == Faster) bpm = 100.0 + 5.0 * t;
            if (kase == Slower) bpm = 140.0 - 5.0 * t;
            if (kase == StepUp && t > 3.0) bpm = 150.0;
            if (kase == Slow) bpm = 30.0;
            if (kase == StartLate) playing = t > 3.03;
            if ((kase == Jump || kase == JumpBack) && !jumped && t > 3.03) { jumped = true; beat += kase == Jump ? 4.2 : -5.8; }
            if (kase == LoopInsideSlice && beat >= 2.0) beat -= 1.0;
            float* p[2] = { b[0].data() + pos, b[1].data() + pos };
            ProcessContext ctx; ctx.channels = p; ctx.numChannels = 2; ctx.numSamples = std::min(block, 384000 - pos); ctx.bpm = bpm; ctx.beat = beat; ctx.playing = playing;
            m.process(ctx);
            if (playing) beat += block * bpm / (60.0 * fs);
        }
        double worst = 0.0; for (size_t i = 4800; i < b[0].size(); ++i) worst = std::max(worst, std::fabs(static_cast<double>(b[0][i]) - 2.0 * b[0][i - 1] + b[0][i - 2]));
        const std::string name = "type " + std::to_string(type) + " case " + std::to_string(kase) + " block " + std::to_string(block) + " at " + std::to_string(static_cast<int>(fs));
        if (kase == Steady) steadyAt[fs] = worst;
        const double steady = steadyAt[fs];
        CHECK_MSG(steady < 1e-3 && worst < 3.0 * steady, name + ": " + std::to_string(worst * 1e6) + "e-6 vs " + std::to_string(steady * 1e6) + "e-6");
        CHECK_MSG(rms(b[0], 192000) > 0.005, name + " level " + std::to_string(rms(b[0], 192000)));
    }
}

TEST("keysfx: chop recovers from a song position that is not a number") {
    for (double bad : { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(), 1e300 }) for (int type = 0; type < 4; ++type) {
        NightrigKeysFx m; neutral(m); setParam(m, "chop.on", 1); setParam(m, "chop.type", static_cast<float>(type)); m.prepare(kFs, 512, 2);
        auto b = sine(2, 96000, 110, kFs, 0.05f);
        for (int pos = 0; pos + 512 <= 96000; pos += 512) {
            float* p[2] = { b[0].data() + pos, b[1].data() + pos };
            ProcessContext ctx; ctx.channels = p; ctx.numChannels = 2; ctx.numSamples = 512; ctx.playing = true; ctx.bpm = 120.0;
            ctx.beat = pos == 24064 ? bad : pos * 2.0 / kFs;
            m.process(ctx);
        }
        CHECK_MSG(rms(b[0], 48000, 95000) > 0.01, "type " + std::to_string(type) + " level " + std::to_string(rms(b[0], 48000, 95000)));
    }
}

TEST("keysfx: the layer sounds the same at any host block size and ends within the reported tail") {
    for (int type = 0; type < static_cast<int>(LayerType::kCount); ++type) {
        auto run = [&](int block) { NightrigKeysFx m; neutral(m); setParam(m, "layer.on", 1); setParam(m, "layer.type", static_cast<float>(type)); setParam(m, "layer.direct", 0); m.prepare(kFs, block, 2); auto b = chords(1.0); render(m, b, block); return b; };
        const auto reference = run(32);
        for (int block : { 100, 777, 1 }) { const auto d = minus(run(block), reference); CHECK_MSG(loudness(d) < loudness(reference) - 90.0, std::to_string(type) + " block " + std::to_string(block) + ": " + std::to_string(loudness(d) - loudness(reference))); }
        for (float release : { 0.0f, 5.0f }) {
            NightrigKeysFx m; neutral(m); setParam(m, "layer.on", 1); setParam(m, "layer.type", static_cast<float>(type)); setParam(m, "layer.release", release); m.prepare(kFs, 256, 2);
            const size_t stop = 96000, end = stop + static_cast<size_t>(m.tailSeconds() * kFs);
            Buffer b(2, std::vector<float>(end + 4800));
            for (size_t i = 0; i < stop; ++i) for (int note : { 48, 55, 60, 64, 69 }) b[0][i] += static_cast<float>(0.06 * std::min(1.0, static_cast<double>(stop - i) / 480.0) * std::sin(kTwoPi * 440.0 * std::pow(2.0, (note - 69) / 12.0) * static_cast<double>(i) / kFs));
            b[1] = b[0]; render(m, b, 256);
            CHECK_MSG(rms(b[0], end) < 0.0011 * rms(b[0], 48000, 90000), std::to_string(type) + " release " + std::to_string(release) + ": " + std::to_string(db(rms(b[0], end) / rms(b[0], 48000, 90000))));
        }
    }
}

TEST("keysfx: changing the layer sound does not let the muted instrument through") {
    NightrigKeysFx m; neutral(m); setParam(m, "layer.on", 1); setParam(m, "layer.level", 0); setParam(m, "layer.direct", 0); m.prepare(kFs, 256, 2);
    auto b = chords(1.0);
    for (int pos = 0; pos + 256 <= 48000; pos += 256) {
        if (pos == 25600) setParam(m, "layer.type", 5);
        float* p[2] = { b[0].data() + pos, b[1].data() + pos }; ProcessContext ctx; ctx.channels = p; ctx.numChannels = 2; ctx.numSamples = 256; m.process(ctx);
    }
    CHECK(rms(b[0], 0, 47872) < 1e-6);
}

TEST("keysfx: chop follows the song position at any host block size") {
    auto run = [](int block) {
        NightrigKeysFx m; starter(m, 7); setParam(m, "chop.on", 1); setParam(m, "chop.type", 1); setParam(m, "chop.rate", 2); m.prepare(kFs, block, 2);
        auto b = chords(2.0);
        for (int pos = 0; pos < 96000; pos += block) {
            float* p[2] = { b[0].data() + pos, b[1].data() + pos };
            ProcessContext ctx; ctx.channels = p; ctx.numChannels = 2; ctx.numSamples = std::min(block, 96000 - pos);
            ctx.bpm = 110.0; ctx.beat = 16.0 + pos * 110.0 / (60.0 * kFs); ctx.playing = true; m.process(ctx);
        }
        return b;
    };
    const auto reference = run(32);
    for (int block : { 64, 512, 4096 }) { const auto d = minus(run(block), reference); CHECK_MSG(rms(d[0]) < 1e-6 && rms(d[1]) < 1e-6, std::to_string(block) + " " + std::to_string(rms(d[0]))); }
}

TEST("keysfx: compressor and touch wah keep the stereo picture") {
    for (const char* id : { "comp.on", "wah.on" }) {
        NightrigKeysFx m; neutral(m); setParam(m, id, 1); m.prepare(kFs, 256, 2);
        auto b = chords(1.0); for (size_t i = 0; i < b[0].size(); ++i) b[1][i] = 0.25f * b[0][i];
        render(m, b, 256);
        double worst = 0.0; for (size_t i = 0; i < b[0].size(); ++i) worst = std::max(worst, std::fabs(static_cast<double>(b[1][i]) - 0.25 * b[0][i]));
        CHECK_MSG(worst < 1e-6, std::string(id) + " " + std::to_string(worst));
    }
}

TEST("keysfx: every switch, type and knob change is click-free") {
    struct Change { std::string id; float from, to; const char* on; };
    std::vector<Change> hard, soft;
    for (const char* s : kSwitches) { hard.push_back({ s, 0, 1, nullptr }); hard.push_back({ s, 1, 0, nullptr }); }
    for (int k = 1; k < kNumKeyboards; ++k) hard.push_back({ "keys.type", static_cast<float>(k - 1), static_cast<float>(k), nullptr });
    for (int t = 1; t < 6; ++t) hard.push_back({ "mod.type", static_cast<float>(t - 1), static_cast<float>(t), "mod.on" });
    for (int t = 1; t < kNumKeyDrives; ++t) hard.push_back({ "drive.type", static_cast<float>(t - 1), static_cast<float>(t), "drive.on" });
    for (int t = 1; t < static_cast<int>(LayerType::kCount); ++t) hard.push_back({ "layer.type", static_cast<float>(t - 1), static_cast<float>(t), "layer.on" });
    for (int t = 1; t < 4; ++t) hard.push_back({ "chop.type", static_cast<float>(t - 1), static_cast<float>(t), "chop.on" });
    hard.push_back({ "chop.rate", 1, 4, "chop.on" }); hard.push_back({ "chop.rate", 4, 0, "chop.on" });
    hard.push_back({ "quality", 0, 2, "drive.on" }); hard.push_back({ "quality", 2, 1, "drive.on" });
    hard.push_back({ "rotary.speed", 1, 2, "rotary.on" }); hard.push_back({ "rotary.speed", 2, 0, "rotary.on" });
    for (const char* id : { "voice.body", "voice.attack", "voice.tone", "voice.strings", "voice.width" }) { soft.push_back({ id, 0, 10, nullptr }); soft.push_back({ id, 10, 0, nullptr }); }
    for (const char* id : { "rotary.balance", "rotary.distance", "rotary.spread", "rotary.accel" }) soft.push_back({ id, 2, 8, "rotary.on" });
    soft.push_back({ "drive.gain", 1, 8, "drive.on" }); soft.push_back({ "drive.level", 3, 7, "drive.on" });
    for (const char* id : { "layer.swell", "layer.release", "layer.tone", "layer.level", "layer.direct" }) soft.push_back({ id, 2, 8, "layer.on" });
    for (const char* id : { "chop.shape", "chop.mix" }) { soft.push_back({ id, 2, 8, "chop.on" }); soft.push_back({ id, 8, 2, "chop.on" }); }
    soft.push_back({ "lofi.mix", 0, 10, "lofi.on" }); soft.push_back({ "lofi.bits", 9, 14, "lofi.on" });
    const size_t firstSoft = hard.size();
    hard.insert(hard.end(), soft.begin(), soft.end());
    for (int block : { 64, 2048 }) for (size_t k = 0; k < hard.size(); ++k) {
        const auto& c = hard[k];
        NightrigKeysFx m; neutral(m); setParam(m, "drive.gain", 1); setParam(m, "voice.body", 7); setParam(m, "voice.tone", 7); setParam(m, "voice.strings", 5);
        if (c.on != nullptr) setParam(m, c.on, 1);
        setParam(m, c.id.c_str(), c.from);
        m.prepare(kFs, block, 2);
        auto b = sine(2, 73728, 110, kFs, 0.05f);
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

TEST("keysfx: the result does not depend on the host block size") {
    auto run = [](int block) { NightrigKeysFx m; starter(m, 4); m.prepare(kFs, block, 2); auto b = chords(1.0); render(m, b, block); return b; };
    const auto reference = run(32);
    for (int block : { 64, 512, 4096 }) CHECK_MSG(run(block) == reference, std::to_string(block));
}

TEST("keysfx: extreme settings, all rates and block sizes stay finite") {
    for (double sr : { 44100.0, 96000.0, 192000.0 }) for (int block : { 16, 777, 8192 }) for (int v = 0; v < 7; ++v) {
        NightrigKeysFx m;
        for (int i = 0; i < m.params().size(); ++i) {
            const auto& s = m.params().spec(i);
            if (s.kind == ParamKind::Choice) m.params().set(i, static_cast<float>(v % static_cast<int>(s.choices.size())));
            else if (s.kind == ParamKind::Float) m.params().set(i, v % 4 == 3 && s.id != "comp.level" && s.id != "drive.level" && s.id != "layer.direct" ? s.min : s.max);
        }
        for (const char* s : kSwitches) setParam(m, s, 1);
        setParam(m, "in.gain", 24); setParam(m, "out.gain", 0); setParam(m, "delay.mix", 5); setParam(m, "chop.mix", 5); // fully reversed, the first slice is silent
        const int nch = 1 + v % 2;
        m.prepare(sr, block, nch);
        auto b = noise(nch, 16384, 7, 1.0f);
        b[0][100] = std::numeric_limits<float>::quiet_NaN(); b[0][300] = std::numeric_limits<float>::infinity();
        render(m, b, block);
        bool ok = true; for (auto& c : b) for (float x : c) ok &= std::isfinite(x) && std::fabs(x) < 64.0f;
        CHECK_MSG(ok && rms(b[0]) > 1e-4, "sr " + std::to_string(sr) + " block " + std::to_string(block) + " variant " + std::to_string(v));
    }
}

TEST("keysfx: changing the sample rate of a used instance equals a fresh one") {
    NightrigKeysFx used; for (const char* s : kSwitches) setParam(used, s, 1);
    for (double sr : { 48000.0, 192000.0, 44100.0, 96000.0 }) {
        NightrigKeysFx fresh; for (const char* s : kSwitches) setParam(fresh, s, 1);
        used.prepare(sr, 256, 2); fresh.prepare(sr, 256, 2);
        auto a = noise(2, 16384, 5), b = a; render(used, a, 256); render(fresh, b, 256);
        CHECK_MSG(a == b, std::to_string(sr));
    }
}

TEST("keysfx: the reported tail covers strings, repeats and reverb") {
    NightrigKeysFx m; neutral(m); const double idle = m.tailSeconds(); CHECK(idle < 0.1);
    setParam(m, "voice.strings", 5); CHECK_NEAR(m.tailSeconds(), idle + 3.2, 0.01);
    setParam(m, "keys.type", 4); CHECK_NEAR(m.tailSeconds(), idle, 0.01); // the organ has no strings
    setParam(m, "reverb.on", 1); setParam(m, "reverb.decay", 4); CHECK_NEAR(m.tailSeconds(), idle + 4.0, 0.01);
    setParam(m, "delay.on", 1); CHECK(m.tailSeconds() > idle + 6.0);
    setParam(m, "delay.on", 0); setParam(m, "reverb.on", 0);
    setParam(m, "layer.on", 1); setParam(m, "layer.release", 10); CHECK_NEAR(m.tailSeconds(), idle + 8.54, 0.01);
    setParam(m, "layer.on", 0); setParam(m, "chop.on", 1); setParam(m, "chop.rate", 0); CHECK_NEAR(m.tailSeconds(), idle + 6.0, 0.01);
}

TEST("params: keys fx ids match the golden list") {
    NightrigKeysFx m;
    std::ifstream golden(std::string(NIGHTRIG_GOLDEN_DIR) + "/keysfx_param_ids.txt"); REQUIRE(golden.good());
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

TEST("state: keys fx round trip, stored state and factory presets for every keyboard") {
    NightrigKeysFx a, b; starter(a, 4); setParam(a, "rotary.speed", 2); setParam(a, "voice.body", 7.25f);
    CHECK(b.loadState(a.saveState()).ok);
    for (int i = 0; i < a.params().size(); ++i) CHECK(a.params().get(i) == b.params().get(i));
    std::ifstream f(std::string(NIGHTRIG_GOLDEN_DIR) + "/keysfx_state_v1.nrstate"); REQUIRE(f.good());
    std::stringstream text; text << f.rdbuf();
    NightrigKeysFx c; CHECK(c.loadState(text.str()).ok);
    CHECK(c.params().getInt(c.params().indexOf("keys.type")) == 4); CHECK(c.params().getInt(c.params().indexOf("rotary.speed")) == 2);
    std::ifstream f2(std::string(NIGHTRIG_GOLDEN_DIR) + "/keysfx_state_v1_layer.nrstate"); REQUIRE(f2.good());
    std::stringstream text2; text2 << f2.rdbuf();
    CHECK(c.loadState(text2.str()).ok);
    for (const auto& [id, v] : std::initializer_list<std::pair<const char*, float>>{ { "keys.type", 7 }, { "layer.on", 1 }, { "layer.type", 5 }, { "layer.release", 7.25f }, { "layer.direct", 3 },
             { "lofi.on", 1 }, { "lofi.bits", 9 }, { "chop.on", 1 }, { "chop.type", 3 }, { "chop.rate", 4 }, { "chop.mix", 6.5f } }) CHECK_MSG(c.params().get(c.params().indexOf(id)) == v, id);
    std::array<int, kNumKeyboards> seen{};
    for (const auto& e : std::filesystem::directory_iterator(std::string(NIGHTRIG_PRESET_DIR) + "/keysfx")) {
        if (e.path().extension() != ".nrpreset") continue;
        std::ifstream p(e.path()); std::stringstream s; s << p.rdbuf();
        NightrigKeysFx m; auto r = m.loadState(s.str());
        CHECK_MSG(r.ok && !r.meta["name"].empty(), e.path().string());
        ++seen[static_cast<size_t>(m.params().getInt(m.params().indexOf("keys.type")))];
        const auto in = chords(2.0); auto out = in; m.prepare(kFs, 256, 2); render(m, out, 256);
        CHECK_MSG(std::fabs(loudness(out) - loudness(in)) < 4.0, e.path().filename().string() + " " + std::to_string(loudness(out) - loudness(in)));
    }
    for (int n : seen) CHECK(n >= 1);
}

TEST("golden: keys fx reference renders match stored fingerprints") {
    std::map<std::string, std::vector<double>> now;
    const auto in = chords(1.0);
    auto add = [&](const std::string& name, int keyboard, std::initializer_list<std::pair<const char*, float>> settings) {
        NightrigKeysFx m; starter(m, keyboard); for (const auto& [id, v] : settings) setParam(m, id, v);
        m.prepare(kFs, 512, 2); auto b = in; render(m, b, 512);
        for (auto& ch : b) for (size_t w = 0; w + 2048 <= ch.size(); w += 2048) now[name].push_back(rms(ch, w, w + 2048));
    };
    for (int k = 0; k < kNumKeyboards; ++k) add("keyboard" + std::to_string(k), k, {});
    for (int t = 0; t < kNumKeyDrives; ++t) add("drive" + std::to_string(t), 2, { { "drive.type", static_cast<float>(t) }, { "drive.gain", 6 } });
    for (int t = 4; t < static_cast<int>(LayerType::kCount); ++t) add("layer" + std::to_string(t), 7, { { "layer.type", static_cast<float>(t) }, { "layer.direct", 3 } });
    for (int t = 0; t < 4; ++t) {
        add("layer" + std::to_string(t), 7, { { "layer.type", static_cast<float>(t) } });
        add("chop" + std::to_string(t), 7, { { "chop.on", 1 }, { "chop.type", static_cast<float>(t) } });
    }
    add("lofi", 7, { { "lofi.on", 1 }, { "lofi.bits", 6 } });
    add("rotary_fast", 4, { { "rotary.speed", 2 } }); add("scanner", 4, { { "mod.on", 1 }, { "rotary.on", 0 } });
    checkFingerprints(std::string(NIGHTRIG_GOLDEN_DIR) + "/keysfx_render_fingerprints.txt", "Nightrig Keys FX", now);
}
